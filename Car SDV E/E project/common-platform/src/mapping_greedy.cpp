#include "mapping_cost_internal.hpp"
#include "mapping_greedy_internal.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace zonalsdv::ee {
namespace {

std::uint64_t function_cpu_load(const FunctionSpec& function,
                                const std::string& scenario_id,
                                const std::string& node_id) {
  std::uint64_t period_ns = 0;
  std::uint64_t execution_ns = 0;
  for (const auto& period : function.periods) {
    if (period.scenario_id == scenario_id) period_ns = period.period_ns;
  }
  for (const auto& cost : function.cpu_costs) {
    if (cost.scenario_id == scenario_id && cost.node_id == node_id) {
      execution_ns = cost.execution_ns_per_job;
    }
  }
  return detail::ceil_divide(execution_ns * cpu_capacity_scale_microcores,
                             period_ns);
}

bool node_supports(const NodeSpec& node, const FunctionSpec& function) {
  for (const auto& interface_id : function.required_interfaces) {
    if (std::find(node.supported_interfaces.begin(),
                  node.supported_interfaces.end(), interface_id) ==
        node.supported_interfaces.end()) {
      return false;
    }
  }
  return function.io_zone.empty() ||
         std::find(node.supported_io_zones.begin(),
                   node.supported_io_zones.end(), function.io_zone) !=
             node.supported_io_zones.end();
}

bool relation_allows(const MappingProblem& problem,
                     const std::vector<std::optional<std::size_t>>& assigned,
                     const detail::CandidatePlacement placement) {
  for (const auto& relation : problem.relations) {
    if (std::find(relation.function_ids.begin(), relation.function_ids.end(),
                  problem.functions[placement.function_index].id) ==
        relation.function_ids.end()) {
      continue;
    }
    for (const auto& member_id : relation.function_ids) {
      const auto member = detail::find_id_index(problem.functions, member_id);
      if (member == placement.function_index || !assigned[member].has_value()) {
        continue;
      }
      const auto member_node = *assigned[member];
      if (relation.kind == FunctionRelationKind::ColocateNode &&
          member_node != placement.node_index) {
        return false;
      }
      if (relation.kind == FunctionRelationKind::SeparateNode &&
          member_node == placement.node_index) {
        return false;
      }
      if (relation.kind == FunctionRelationKind::SeparateFailureDomain &&
          (problem.nodes[placement.node_index].failure_domain_id.empty() ||
           problem.nodes[placement.node_index].failure_domain_id ==
               problem.nodes[member_node].failure_domain_id)) {
        return false;
      }
    }
  }
  return true;
}

struct TrafficScore {
  std::uint64_t value;
  bool path_limit_reached;
};

TrafficScore incremental_traffic(
    const MappingProblem& problem,
    const std::vector<std::optional<std::size_t>>& assigned,
    const detail::CandidatePlacement placement,
    detail::PathExplorationBudget& path_budget,
    const detail::GreedyRouteLookup route_lookup,
    detail::GreedyMappingExecution* execution) {
  std::uint64_t total = 0;
  for (const auto& edge : problem.edges) {
    const auto source =
        detail::find_id_index(problem.functions, edge.source_function_id);
    const auto destination =
        detail::find_id_index(problem.functions, edge.destination_function_id);
    std::size_t source_node = placement.node_index;
    std::size_t destination_node = placement.node_index;
    if (source == placement.function_index && assigned[destination].has_value()) {
      destination_node = *assigned[destination];
    } else if (destination == placement.function_index &&
               assigned[source].has_value()) {
      source_node = *assigned[source];
    } else {
      continue;
    }
    if (source_node == destination_node) continue;
    const auto route = detail::timed_greedy_route_lookup(
        problem, source_node, destination_node, path_budget, route_lookup,
        execution);
    if (route.limit_reached) return {0, true};
    if (!route.selected_path.has_value()) {
      return {std::numeric_limits<std::uint64_t>::max(), false};
    }
    for (const auto& rate : edge.rates) {
      const auto traffic = detail::ceil_divide(
          edge.payload_bytes * rate.messages_numerator,
          rate.messages_denominator);
      for (std::size_t hop = 0; hop < route.selected_path->size(); ++hop) {
        detail::saturating_add(total, traffic);
      }
    }
  }
  return {total, false};
}

MappingCandidateResult greedy_mapping(const MappingProblem& problem,
                                       const bool communication_aware,
                                       const GreedySearchLimits limits,
                                       const detail::GreedyRouteLookup route_lookup,
                                       detail::GreedyMappingExecution* execution) {
  if (auto invalid = detail::validate_problem(problem); invalid.has_value()) {
    return detail::invalid_problem_result(std::move(*invalid));
  }
  std::vector<std::optional<std::size_t>> assigned(problem.functions.size());
  std::vector<std::uint64_t> memory_load(problem.nodes.size(), 0);
  std::vector<std::vector<std::uint64_t>> cpu_load(
      problem.scenarios.size(),
      std::vector<std::uint64_t>(problem.nodes.size(), 0));
  detail::PathExplorationBudget path_budget{
      limits.maximum_path_exploration_steps};

  const auto finish = [&](MappingCandidateResult result) {
    result.path_exploration_steps = path_budget.steps;
    return result;
  };

  for (std::size_t function_index = 0;
       function_index < problem.functions.size(); ++function_index) {
    const auto& function = problem.functions[function_index];
    std::optional<std::size_t> best_node;
    std::tuple<std::uint64_t, std::uint64_t, std::uint64_t, std::size_t>
        best_score;
    for (const auto& node_id : function.allowed_nodes) {
      const auto node_index = detail::find_id_index(problem.nodes, node_id);
      const auto& node = problem.nodes[node_index];
      const detail::CandidatePlacement placement{function_index, node_index};
      if (!node_supports(node, function) ||
          !relation_allows(problem, assigned, placement) ||
          function.memory_bytes > node.memory_capacity_bytes -
                                      memory_load[node_index]) {
        continue;
      }
      std::uint64_t worst_cpu = 0;
      bool capacity_fits = true;
      for (std::size_t scenario_index = 0;
           scenario_index < problem.scenarios.size(); ++scenario_index) {
        const auto demand = function_cpu_load(
            function, problem.scenarios[scenario_index].id, node.id);
        if (demand > node.cpu_capacity_microcores -
                         cpu_load[scenario_index][node_index]) {
          capacity_fits = false;
          break;
        }
        for (std::size_t existing_node = 0;
             existing_node < problem.nodes.size(); ++existing_node) {
          auto load = cpu_load[scenario_index][existing_node];
          if (existing_node == node_index) load += demand;
          worst_cpu = std::max(
              worst_cpu,
              detail::normalized_ratio(
                  load, problem.nodes[existing_node].cpu_capacity_microcores));
        }
      }
      if (!capacity_fits) continue;
      std::uint64_t worst_memory = 0;
      for (std::size_t existing_node = 0;
           existing_node < problem.nodes.size(); ++existing_node) {
        auto load = memory_load[existing_node];
        if (existing_node == node_index) load += function.memory_bytes;
        worst_memory = std::max(
            worst_memory,
            detail::normalized_ratio(
                load, problem.nodes[existing_node].memory_capacity_bytes));
      }
      const auto traffic = communication_aware
                               ? incremental_traffic(problem, assigned, placement,
                                                     path_budget, route_lookup,
                                                     execution)
                               : TrafficScore{0, false};
      if (traffic.path_limit_reached) {
        MappingCandidateResult result;
        result.status = MappingCandidateStatus::SearchLimitReached;
        result.path_exploration_limit_reached = true;
        return finish(std::move(result));
      }
      const auto score =
          std::make_tuple(traffic.value, worst_cpu, worst_memory, node_index);
      if (!best_node.has_value() || score < best_score) {
        best_node = node_index;
        best_score = score;
      }
    }
    if (!best_node.has_value()) {
      MappingCandidateResult result;
      result.status = MappingCandidateStatus::HeuristicNoCandidateFound;
      return finish(std::move(result));
    }
    assigned[function_index] = *best_node;
    detail::saturating_add(memory_load[*best_node], function.memory_bytes);
    for (std::size_t scenario_index = 0;
         scenario_index < problem.scenarios.size(); ++scenario_index) {
      detail::saturating_add(
          cpu_load[scenario_index][*best_node],
          function_cpu_load(function, problem.scenarios[scenario_index].id,
                            problem.nodes[*best_node].id));
    }
  }

  std::vector<std::size_t> nodes;
  for (const auto node : assigned) nodes.push_back(*node);
  auto mapping = detail::mapping_from_nodes(problem, nodes);
  const auto route_status = detail::add_canonical_routes(
      problem, nodes, path_budget, route_lookup, execution, mapping);
  if (route_status != detail::CanonicalRouteStatus::Complete) {
    MappingCandidateResult result;
    result.status = route_status == detail::CanonicalRouteStatus::LimitReached
                        ? MappingCandidateStatus::SearchLimitReached
                        : MappingCandidateStatus::HeuristicNoCandidateFound;
    result.path_exploration_limit_reached =
        route_status == detail::CanonicalRouteStatus::LimitReached;
    return finish(std::move(result));
  }
  const auto before_evaluation = std::chrono::steady_clock::now();
  auto evaluation = evaluate_mapping_cost(problem, mapping);
  if (execution != nullptr) {
    const auto after_evaluation = std::chrono::steady_clock::now();
    execution->validation_evaluation_elapsed_ns =
        static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                after_evaluation - before_evaluation)
                .count());
    execution->metrics = std::move(evaluation.metrics);
  }
  if (!evaluation.validation.feasible()) {
    MappingCandidateResult result;
    result.status = MappingCandidateStatus::HeuristicNoCandidateFound;
    result.validation = std::move(evaluation.validation);
    return finish(std::move(result));
  }
  MappingCandidateResult result;
  result.status = MappingCandidateStatus::CandidateFound;
  result.mapping = std::move(mapping);
  result.cost = evaluation.cost;
  result.validation = std::move(evaluation.validation);
  return finish(std::move(result));
}

}

MappingCandidateResult capacity_aware_greedy_mapping(
    const MappingProblem& problem, const GreedySearchLimits limits) {
  return greedy_mapping(problem, false, limits, detail::bounded_bfs_route_lookup,
                        nullptr);
}

MappingCandidateResult communication_aware_greedy_mapping(
    const MappingProblem& problem, const GreedySearchLimits limits) {
  return greedy_mapping(problem, true, limits, detail::bounded_bfs_route_lookup,
                        nullptr);
}

}

namespace zonalsdv::ee::detail {

GreedyRouteLookupResult bounded_bfs_route_lookup(
    const MappingProblem& problem, const std::size_t source_node,
    const std::size_t destination_node, PathExplorationBudget& budget) {
  bool limit_reached = false;
  auto path = first_canonical_path(problem, source_node, destination_node, budget,
                                   limit_reached);
  const auto materialized_path_count =
      path.has_value() && !limit_reached ? 1U : 0U;
  return {std::move(path), limit_reached,
          materialized_path_count};
}

GreedyMappingExecution communication_aware_greedy_mapping_with_lookup(
    const MappingProblem& problem, const GreedySearchLimits limits,
    const GreedyRouteLookup route_lookup) {
  GreedyMappingExecution execution;
  execution.candidate =
      greedy_mapping(problem, true, limits, route_lookup, &execution);
  return execution;
}

}
