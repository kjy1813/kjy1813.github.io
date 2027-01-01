#include "mapping_solver_fixture.hpp"

#include <array>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace zonalsdv::ee::solver_fixture {
namespace {

constexpr std::size_t node_count = 4;
constexpr std::uint64_t period_ns = 10'000'000;
constexpr std::uint64_t node_cpu_capacity = 1'000'000;
constexpr std::uint64_t node_memory_capacity = 1'024;
constexpr std::uint64_t link_capacity = 1'000'000;
constexpr std::array<const char*, 3> scenario_ids = {
    "steady", "perception-burst", "logging-burst"};
constexpr std::array<std::uint64_t, 3> execution_bases = {
    260'000, 360'000, 320'000};
constexpr std::array<std::uint64_t, 3> rate_bases = {40, 90, 70};

std::uint64_t bounded_range_v1(std::mt19937_64& generator,
                               const std::uint64_t inclusive_maximum) {
  const auto bound = inclusive_maximum + 1;
  const auto threshold = (std::uint64_t{0} - bound) % bound;
  auto value = generator();
  while (value < threshold) value = generator();
  return value % bound;
}

std::string node_id(const std::size_t index) {
  return "node-" + std::to_string(index);
}

std::string link_id(const std::size_t source,
                    const std::size_t destination) {
  return node_id(source) + "-to-" + node_id(destination);
}

std::array<std::size_t, 2> allowed_nodes(const std::size_t function_index) {
  return {function_index % node_count, (function_index + 1) % node_count};
}

bool supported_size(const std::size_t function_count) {
  return function_count == 4 || function_count == 8 || function_count == 16 ||
         function_count == 32 || function_count == 64;
}

void validate_config(const SizeControlledFixtureConfig& config) {
  if (!supported_size(config.function_count)) {
    throw std::invalid_argument(
        "size-controlled fixture supports 4, 8, 16, 32, or 64 functions");
  }
  const auto& objective = config.objective_config;
  if (objective.scenario_weight == 0 || objective.cpu_scale_ppm == 0 ||
      objective.traffic_scale_bytes_per_second == 0 ||
      (objective.cpu_weight == 0 && objective.traffic_weight == 0)) {
    throw std::invalid_argument("objective weights and scales are invalid");
  }
}

void add_nodes_and_links(MappingProblem& problem) {
  for (std::size_t index = 0; index < node_count; ++index) {
    problem.nodes.push_back({node_id(index), node_cpu_capacity,
                             node_memory_capacity, {}, {},
                             "domain-" + std::to_string(index)});
  }
  for (std::size_t source = 0; source < node_count; ++source) {
    for (std::size_t destination = 0; destination < node_count; ++destination) {
      if (source == destination) continue;
      problem.links.push_back({link_id(source, destination), node_id(source),
                               node_id(destination), link_capacity});
    }
  }
}

FunctionSpec make_function(const std::size_t function_index,
                           std::mt19937_64& generator) {
  const auto allowed = allowed_nodes(function_index);
  FunctionSpec function{"function-" + std::to_string(function_index),
                        period_ns,
                        16,
                        {node_id(allowed[0]), node_id(allowed[1])},
                        {},
                        "",
                        {},
                        {}};
  for (const auto* scenario_id : scenario_ids) {
    function.periods.push_back({scenario_id, period_ns});
  }
  for (std::size_t scenario = 0; scenario < scenario_ids.size(); ++scenario) {
    for (const auto node : allowed) {
      const auto execution = execution_bases[scenario] +
                             bounded_range_v1(generator, 100'000) +
                             ((function_index + node) % 3) * 10'000;
      function.cpu_costs.push_back(
          {scenario_ids[scenario], node_id(node), execution});
    }
  }
  return function;
}

DependencyEdge make_edge(const std::size_t edge_index,
                         std::mt19937_64& generator) {
  DependencyEdge edge{"edge-" + std::to_string(edge_index),
                      "function-" + std::to_string(edge_index),
                      "function-" + std::to_string(edge_index + 1),
                      128 + (edge_index % 4) * 32,
                      {}};
  for (std::size_t scenario = 0; scenario < scenario_ids.size(); ++scenario) {
    edge.rates.push_back({scenario_ids[scenario],
                          rate_bases[scenario] +
                              bounded_range_v1(generator, 20),
                          1});
  }
  return edge;
}

EdgeRouteCandidateSet make_routes(const std::size_t edge_index) {
  EdgeRouteCandidateSet routes{"edge-" + std::to_string(edge_index), {}};
  const auto source_nodes = allowed_nodes(edge_index);
  const auto destination_nodes = allowed_nodes(edge_index + 1);
  for (const auto source : source_nodes) {
    for (const auto destination : destination_nodes) {
      std::vector<std::string> links;
      if (source != destination) links.push_back(link_id(source, destination));
      routes.candidates.push_back({source, destination, std::move(links)});
    }
  }
  return routes;
}

SolverObjectiveConfig make_objective(
    const SizeControlledFixtureConfig& config) {
  SolverObjectiveConfig objective{
      config.objective,
      {},
      config.objective_config.cpu_weight,
      config.objective_config.traffic_weight,
      config.objective_config.cpu_scale_ppm,
      config.objective_config.traffic_scale_bytes_per_second};
  for (const auto* scenario_id : scenario_ids) {
    objective.scenario_weights.push_back(
        {scenario_id, config.objective_config.scenario_weight});
  }
  return objective;
}

}

const char* partition_name(const SizeControlledPartition partition) noexcept {
  switch (partition) {
    case SizeControlledPartition::Train:
      return "train";
    case SizeControlledPartition::Validation:
      return "validation";
    case SizeControlledPartition::Holdout:
      return "holdout";
  }
  return "unknown";
}

MappingSolverInput make_size_controlled_input(
    const SizeControlledFixtureConfig& config) {
  validate_config(config);
  std::mt19937_64 generator{config.seed};
  MappingProblem problem;
  for (const auto* scenario_id : scenario_ids) {
    problem.scenarios.push_back({scenario_id});
  }
  add_nodes_and_links(problem);
  for (std::size_t index = 0; index < config.function_count; ++index) {
    problem.functions.push_back(make_function(index, generator));
  }
  std::vector<EdgeRouteCandidateSet> route_candidates;
  for (std::size_t index = 0; index + 1 < config.function_count; ++index) {
    problem.edges.push_back(make_edge(index, generator));
    route_candidates.push_back(make_routes(index));
  }
  return {std::move(problem), std::move(route_candidates),
          make_objective(config)};
}

}
