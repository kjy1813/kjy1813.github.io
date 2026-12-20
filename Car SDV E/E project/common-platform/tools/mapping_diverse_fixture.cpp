#include "mapping_solver_fixture.hpp"

#include <algorithm>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace zonalsdv::ee::solver_fixture {
namespace {

constexpr std::uint64_t period_ns = 10'000'000;
constexpr std::uint64_t function_memory_bytes = 16;

std::uint64_t bounded_range_v1(std::mt19937_64& generator,
                               const std::uint64_t inclusive_maximum) {
  const auto bound = inclusive_maximum + 1;
  const auto threshold = (std::uint64_t{0} - bound) % bound;
  auto value = generator();
  while (value < threshold) value = generator();
  return value % bound;
}

std::string node_id(const std::size_t index) {
  return "ecu-" + std::to_string(index);
}

std::string function_id(const std::size_t index) {
  return "function-" + std::to_string(index);
}

std::string link_id(const std::size_t source,
                    const std::size_t destination) {
  return node_id(source) + "-to-" + node_id(destination);
}

std::uint64_t partition_seed(const DiversifiedFixtureConfig& config) {
  switch (config.partition) {
    case SizeControlledPartition::Train:
      return config.seed ^ 0x243f6a8885a308d3ULL;
    case SizeControlledPartition::Validation:
      return config.seed ^ 0x13198a2e03707344ULL;
    case SizeControlledPartition::Holdout:
      return config.seed ^ 0xa4093822299f31d0ULL;
  }
  return config.seed;
}

void validate_config(const DiversifiedFixtureConfig& config) {
  if (config.function_count < 3 || config.function_count > 64 ||
      config.node_count < 3 || config.node_count > 8 ||
      config.options_per_function == 0 ||
      config.options_per_function > config.node_count ||
      config.scenario_count == 0 || config.scenario_count > 8 ||
      config.node_cpu_capacity_microcores == 0 ||
      config.node_memory_capacity_bytes == 0 ||
      config.link_capacity_bytes_per_second == 0) {
    throw std::invalid_argument("diversified fixture controls are invalid");
  }
  const auto maximum_pairs = config.function_count / 2;
  if (config.maximum_fan_out == 0 ||
      config.maximum_fan_out >
          std::min<std::size_t>(8, config.function_count - 1) ||
      config.colocate_pair_count > maximum_pairs ||
      config.separate_node_pair_count > maximum_pairs ||
      config.separate_domain_pair_count > maximum_pairs ||
      config.colocate_pair_count + config.separate_node_pair_count +
              config.separate_domain_pair_count >
          maximum_pairs) {
    throw std::invalid_argument("diversified fixture controls are invalid");
  }
  const auto& objective = config.objective_config;
  if (objective.scenario_weight == 0 || objective.cpu_scale_ppm == 0 ||
      objective.traffic_scale_bytes_per_second == 0 ||
      (objective.cpu_weight == 0 && objective.traffic_weight == 0)) {
    throw std::invalid_argument("objective weights and scales are invalid");
  }
}

std::size_t allowed_start(const DiversifiedFixtureConfig& config,
                          const std::size_t function_index) {
  if (function_index < 2 * config.colocate_pair_count) {
    return (function_index / 2) % config.node_count;
  }
  return function_index % config.node_count;
}

std::vector<std::size_t> allowed_indices(
    const DiversifiedFixtureConfig& config,
    const std::size_t function_index) {
  std::vector<std::size_t> indices;
  const auto start = allowed_start(config, function_index);
  for (std::size_t option = 0; option < config.options_per_function; ++option) {
    indices.push_back((start + option) % config.node_count);
  }
  return indices;
}

FunctionSpec make_function(const DiversifiedFixtureConfig& config,
                           const std::size_t function_index,
                           std::mt19937_64& generator) {
  FunctionSpec function{function_id(function_index), period_ns,
                        function_memory_bytes, {}, {}, "", {}, {}};
  const auto allowed = allowed_indices(config, function_index);
  for (const auto node : allowed) function.allowed_nodes.push_back(node_id(node));
  for (std::size_t scenario = 0; scenario < config.scenario_count; ++scenario) {
    const auto scenario_id = "scenario-" + std::to_string(scenario);
    function.periods.push_back({scenario_id, period_ns});
    for (std::size_t option = 0; option < allowed.size(); ++option) {
      const auto node = allowed[option];
      const auto dimension =
          function_index * config.options_per_function + option;
      const auto rank = dimension % 2 == 0
                            ? scenario
                            : config.scenario_count - scenario - 1;
      const auto execution = 100'000 + rank * 20'000 +
                             bounded_range_v1(generator, 5'000) +
                             ((function_index + node) % 4) * 5'000;
      function.cpu_costs.push_back({scenario_id, node_id(node), execution});
    }
  }
  return function;
}

void add_relations(const DiversifiedFixtureConfig& config,
                   MappingProblem& problem) {
  std::size_t pair = 0;
  const auto append = [&](const FunctionRelationKind kind,
                          const std::size_t count) {
    for (std::size_t index = 0; index < count; ++index, ++pair) {
      problem.relations.push_back(
          {kind, {function_id(2 * pair), function_id(2 * pair + 1)}});
    }
  };
  append(FunctionRelationKind::ColocateNode, config.colocate_pair_count);
  append(FunctionRelationKind::SeparateNode, config.separate_node_pair_count);
  append(FunctionRelationKind::SeparateFailureDomain,
         config.separate_domain_pair_count);
}

EdgeRouteCandidateSet make_routes(const DiversifiedFixtureConfig& config,
                                  const DependencyEdge& edge,
                                  const std::size_t source,
                                  const std::size_t destination) {
  EdgeRouteCandidateSet routes{edge.id, {}};
  for (const auto source_node : allowed_indices(config, source)) {
    for (const auto destination_node : allowed_indices(config, destination)) {
      std::vector<std::string> links;
      if (source_node != destination_node) {
        links.push_back(link_id(source_node, destination_node));
      }
      routes.candidates.push_back(
          {source_node, destination_node, std::move(links)});
    }
  }
  return routes;
}

SolverObjectiveConfig make_objective(
    const DiversifiedFixtureConfig& config) {
  SolverObjectiveConfig objective{
      config.objective, {}, config.objective_config.cpu_weight,
      config.objective_config.traffic_weight,
      config.objective_config.cpu_scale_ppm,
      config.objective_config.traffic_scale_bytes_per_second};
  for (std::size_t scenario = 0; scenario < config.scenario_count; ++scenario) {
    objective.scenario_weights.push_back(
        {"scenario-" + std::to_string(scenario),
         config.objective_config.scenario_weight});
  }
  return objective;
}

}

MappingSolverInput make_diversified_input(
    const DiversifiedFixtureConfig& config) {
  validate_config(config);
  std::mt19937_64 generator{partition_seed(config)};
  MappingProblem problem;
  for (std::size_t scenario = 0; scenario < config.scenario_count; ++scenario) {
    problem.scenarios.push_back({"scenario-" + std::to_string(scenario)});
  }
  for (std::size_t node = 0; node < config.node_count; ++node) {
    const auto failure_domain = node % 2;
    problem.nodes.push_back(
        {node_id(node), config.node_cpu_capacity_microcores,
          config.node_memory_capacity_bytes, {}, {},
          "failure-domain-" + std::to_string(failure_domain)});
  }
  for (std::size_t source = 0; source < config.node_count; ++source) {
    for (std::size_t destination = 0; destination < config.node_count;
         ++destination) {
      if (source != destination) {
        problem.links.push_back(
            {link_id(source, destination), node_id(source), node_id(destination),
             config.link_capacity_bytes_per_second});
      }
    }
  }
  for (std::size_t function = 0; function < config.function_count; ++function) {
    problem.functions.push_back(make_function(config, function, generator));
  }
  add_relations(config, problem);
  std::vector<EdgeRouteCandidateSet> routes;
  for (std::size_t source = 0; source < config.function_count; ++source) {
    const auto end = std::min(config.function_count,
                              source + config.maximum_fan_out + 1);
    for (std::size_t destination = source + 1; destination < end;
         ++destination) {
      DependencyEdge edge{
          "edge-" + std::to_string(source) + "-to-" +
              std::to_string(destination),
          function_id(source), function_id(destination),
           128 + ((source + destination) % 4) * 32, {}};
      const auto edge_index = problem.edges.size();
      for (std::size_t scenario = 0; scenario < config.scenario_count;
           ++scenario) {
        const auto rank = edge_index % 2 == 0
                              ? scenario
                              : config.scenario_count - scenario - 1;
        edge.rates.push_back({"scenario-" + std::to_string(scenario),
                               20 + rank * 10 +
                                   bounded_range_v1(generator, 3),
                               1});
      }
      routes.push_back(make_routes(config, edge, source, destination));
      problem.edges.push_back(std::move(edge));
    }
  }
  return {std::move(problem), std::move(routes), make_objective(config)};
}

}
