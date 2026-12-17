#include "mapping_baseline_internal.hpp"

#include <utility>
#include <vector>

namespace zonalsdv::ee {

MappingCandidateResult exhaustive_mapping_oracle(
    const MappingProblem& problem, const ExhaustiveSearchLimits limits) {
  if (auto invalid = detail::validate_problem(problem); invalid.has_value()) {
    return detail::invalid_problem_result(std::move(*invalid));
  }

  MappingCandidateResult result;
  result.assignment_space_complete = true;
  result.routing_space_complete = true;
  bool stopped = false;
  const auto total_assignment_combinations =
      detail::assignment_combination_count(problem);
  std::vector<std::size_t> nodes(problem.functions.size(), 0);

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

  const auto enumerate_routes = [&](const auto& self, const std::size_t edge_index,
                                    FunctionMapping& mapping) -> void {
    if (stopped) return;
    if (edge_index == problem.edges.size()) {
      if (result.route_combinations_evaluated >=
          limits.maximum_route_combinations) {
        stopped = true;
        result.assignment_space_complete =
            total_assignment_combinations.has_value() &&
            result.assignment_combinations_evaluated ==
                *total_assignment_combinations;
        result.routing_space_complete = false;
        return;
      }
      ++result.route_combinations_evaluated;
      consider_mapping(mapping);
      return;
    }
    const auto& edge = problem.edges[edge_index];
    const auto source =
        detail::find_id_index(problem.functions, edge.source_function_id);
    const auto destination =
        detail::find_id_index(problem.functions, edge.destination_function_id);
    const auto paths =
        detail::canonical_paths(problem, nodes[source], nodes[destination]);
    for (const auto& path : paths) {
      EdgeRoute route{edge.id, {}};
      for (const auto link_index : path) {
        route.link_ids.push_back(problem.links[link_index].id);
      }
      mapping.routes.push_back(std::move(route));
      self(self, edge_index + 1, mapping);
      mapping.routes.pop_back();
      if (stopped) return;
    }
  };

  const auto enumerate_assignments = [&](const auto& self,
                                         const std::size_t function_index) -> void {
    if (stopped) return;
    if (function_index == problem.functions.size()) {
      if (result.assignment_combinations_evaluated >=
          limits.maximum_assignment_combinations) {
        stopped = true;
        result.assignment_space_complete = false;
        result.routing_space_complete = false;
        return;
      }
      ++result.assignment_combinations_evaluated;
      auto mapping = detail::mapping_from_nodes(problem, nodes);
      enumerate_routes(enumerate_routes, 0, mapping);
      return;
    }
    for (const auto& node_id : problem.functions[function_index].allowed_nodes) {
      nodes[function_index] = detail::find_id_index(problem.nodes, node_id);
      self(self, function_index + 1);
      if (stopped) return;
    }
  };

  enumerate_assignments(enumerate_assignments, 0);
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
