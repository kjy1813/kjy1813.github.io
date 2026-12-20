#include "mapping_solver_bridge_greedy.hpp"

#include <algorithm>
#include <cstddef>

namespace zonalsdv::ee::solver_bridge {

GreedyBridgeResult run_greedy_bridge(const MappingSolverInput& input,
                                     const std::uint64_t maximum_path_steps) {
  const auto greedy = communication_aware_greedy_mapping(
      input.problem, {maximum_path_steps});
  GreedyBridgeResult result;
  result.greedy_status = greedy.status;
  result.path_exploration_steps = greedy.path_exploration_steps;
  result.path_exploration_limit_reached =
      greedy.path_exploration_limit_reached;
  if (greedy.status != MappingCandidateStatus::CandidateFound ||
      !greedy.mapping.has_value()) {
    return result;
  }

  const auto& mapping = *greedy.mapping;
  for (const auto& function : input.problem.functions) {
    const auto matches = std::count_if(
        mapping.assignments.begin(), mapping.assignments.end(),
        [&function](const auto& assignment) {
          return assignment.function_id == function.id;
        });
    if (matches == 0) {
      result.projection_status = GreedyProjectionStatus::AssignmentUnavailable;
      return result;
    }
    if (matches != 1) {
      result.projection_status = GreedyProjectionStatus::AssignmentAmbiguous;
      return result;
    }
    const auto assignment = std::find_if(
        mapping.assignments.begin(), mapping.assignments.end(),
        [&function](const auto& candidate) {
          return candidate.function_id == function.id;
        });
    const auto node = std::find_if(
        input.problem.nodes.begin(), input.problem.nodes.end(),
        [&assignment](const auto& candidate) {
          return candidate.id == assignment->node_id;
        });
    if (node == input.problem.nodes.end()) {
      result.projection_status = GreedyProjectionStatus::AssignmentUnavailable;
      return result;
    }
    result.assignment_node_indices.push_back(static_cast<std::size_t>(
        std::distance(input.problem.nodes.begin(), node)));
  }

  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    const auto routes = std::count_if(
        mapping.routes.begin(), mapping.routes.end(),
        [&edge](const auto& route) { return route.edge_id == edge.id; });
    if (routes == 0) {
      result.projection_status = GreedyProjectionStatus::RouteUnavailable;
      return result;
    }
    if (routes != 1) {
      result.projection_status = GreedyProjectionStatus::RouteAmbiguous;
      return result;
    }
    const auto route = std::find_if(
        mapping.routes.begin(), mapping.routes.end(),
        [&edge](const auto& candidate) { return candidate.edge_id == edge.id; });
    const auto source_function = std::find_if(
        input.problem.functions.begin(), input.problem.functions.end(),
        [&edge](const auto& function) {
          return function.id == edge.source_function_id;
        });
    const auto destination_function = std::find_if(
        input.problem.functions.begin(), input.problem.functions.end(),
        [&edge](const auto& function) {
          return function.id == edge.destination_function_id;
        });
    const auto source_index = static_cast<std::size_t>(std::distance(
        input.problem.functions.begin(), source_function));
    const auto destination_index = static_cast<std::size_t>(std::distance(
        input.problem.functions.begin(), destination_function));
    if (edge_index >= input.route_candidates.size()) {
      result.projection_status = GreedyProjectionStatus::RouteUnavailable;
      return result;
    }
    const auto& candidates = input.route_candidates[edge_index].candidates;
    std::vector<std::size_t> matches;
    for (std::size_t candidate_index = 0; candidate_index < candidates.size();
         ++candidate_index) {
      const auto& candidate = candidates[candidate_index];
      if (candidate.source_node_index ==
              result.assignment_node_indices[source_index] &&
          candidate.destination_node_index ==
              result.assignment_node_indices[destination_index] &&
          candidate.link_ids == route->link_ids) {
        matches.push_back(candidate_index);
      }
    }
    if (matches.empty()) {
      result.projection_status = GreedyProjectionStatus::RouteUnavailable;
      return result;
    }
    if (matches.size() != 1) {
      result.projection_status = GreedyProjectionStatus::RouteAmbiguous;
      return result;
    }
    result.route_candidate_indices.push_back(matches.front());
  }

  result.projection_status = GreedyProjectionStatus::Exact;
  result.candidate = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);
  return result;
}

}
