#include "mapping_baseline_internal.hpp"

#include <utility>
#include <vector>

namespace zonalsdv::ee {
namespace {

bool advance_offsets(std::vector<std::size_t>& offsets,
                     const std::vector<std::size_t>& sizes) {
  for (std::size_t reverse = offsets.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    ++offsets[index];
    if (offsets[index] < sizes[index]) return true;
    offsets[index] = 0;
  }
  return false;
}

}

MappingCandidateResult exhaustive_mapping_oracle(
    const MappingProblem& problem, const ExhaustiveSearchLimits limits) {
  if (auto invalid = detail::validate_problem(problem); invalid.has_value()) {
    return detail::invalid_problem_result(std::move(*invalid));
  }

  MappingCandidateResult result;
  result.assignment_space_complete = true;
  result.routing_space_complete = true;
  detail::PathExplorationBudget path_budget{
      limits.maximum_path_exploration_steps};
  const auto total_assignments = detail::assignment_combination_count(problem);
  std::vector<std::size_t> assignment_offsets(problem.functions.size(), 0);
  std::vector<std::size_t> assignment_sizes;
  for (const auto& function : problem.functions) {
    assignment_sizes.push_back(function.allowed_nodes.size());
  }
  bool stopped = false;

  const auto consider_mapping = [&](FunctionMapping mapping) {
    auto evaluation = evaluate_mapping_cost(problem, mapping);
    if (!evaluation.validation.feasible()) return;
    if (!result.cost.has_value() ||
        mapping_cost_less(*evaluation.cost, *result.cost)) {
      result.mapping = std::move(mapping);
      result.cost = evaluation.cost;
      result.validation = std::move(evaluation.validation);
    }
  };

  bool assignments_remain = true;
  while (assignments_remain && !stopped) {
    if (result.assignment_combinations_evaluated >=
        limits.maximum_assignment_combinations) {
      result.assignment_space_complete = false;
      result.routing_space_complete = false;
      stopped = true;
      break;
    }
    ++result.assignment_combinations_evaluated;
    std::vector<std::size_t> nodes;
    for (std::size_t index = 0; index < problem.functions.size(); ++index) {
      nodes.push_back(detail::find_id_index(
          problem.nodes,
          problem.functions[index].allowed_nodes[assignment_offsets[index]]));
    }

    std::vector<std::vector<detail::LinkPath>> paths_by_edge;
    bool assignment_has_routes = true;
    for (const auto& edge : problem.edges) {
      const auto source =
          detail::find_id_index(problem.functions, edge.source_function_id);
      const auto destination = detail::find_id_index(
          problem.functions, edge.destination_function_id);
      std::vector<detail::LinkPath> paths;
      const auto path_status = detail::visit_canonical_paths(
          problem, nodes[source], nodes[destination], path_budget,
          [&](const detail::LinkPath& path) {
            paths.push_back(path);
            return true;
          });
      if (path_status == detail::PathExplorationStatus::LimitReached) {
        result.path_exploration_limit_reached = true;
        result.routing_space_complete = false;
        stopped = true;
        break;
      }
      if (paths.empty()) assignment_has_routes = false;
      paths_by_edge.push_back(std::move(paths));
      if (!assignment_has_routes) break;
    }

    if (!stopped && assignment_has_routes) {
      std::vector<std::size_t> route_offsets(problem.edges.size(), 0);
      std::vector<std::size_t> route_sizes;
      for (const auto& paths : paths_by_edge) {
        route_sizes.push_back(paths.size());
      }
      bool routes_remain = true;
      while (routes_remain) {
        if (result.route_combinations_evaluated >=
            limits.maximum_route_combinations) {
          result.routing_space_complete = false;
          stopped = true;
          break;
        }
        ++result.route_combinations_evaluated;
        auto mapping = detail::mapping_from_nodes(problem, nodes);
        for (std::size_t edge_index = 0; edge_index < problem.edges.size();
             ++edge_index) {
          EdgeRoute route{problem.edges[edge_index].id, {}};
          const auto& path =
              paths_by_edge[edge_index][route_offsets[edge_index]];
          for (const auto link_index : path) {
            route.link_ids.push_back(problem.links[link_index].id);
          }
          mapping.routes.push_back(std::move(route));
        }
        consider_mapping(std::move(mapping));
        routes_remain = advance_offsets(route_offsets, route_sizes);
      }
    }
    assignments_remain =
        advance_offsets(assignment_offsets, assignment_sizes);
  }

  if (stopped && result.assignment_space_complete) {
    result.assignment_space_complete =
        total_assignments.has_value() &&
        result.assignment_combinations_evaluated == *total_assignments;
  }
  result.path_exploration_steps = path_budget.steps;
  if (stopped) {
    result.status = MappingCandidateStatus::SearchLimitReached;
  } else if (result.mapping.has_value()) {
    result.status = MappingCandidateStatus::CandidateFound;
  } else {
    result.status = MappingCandidateStatus::ExhaustiveNoFeasibleMapping;
  }
  return result;
}

}
