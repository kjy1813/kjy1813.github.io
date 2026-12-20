#include "mapping_solver_internal.hpp"

#include "mapping_validator_internal.hpp"

#include <chrono>
#include <utility>

namespace zonalsdv::ee {
namespace {

bool advance(std::vector<std::size_t>& positions,
             const std::vector<std::vector<std::size_t>>& choices) {
  for (std::size_t reverse = positions.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    ++positions[index];
    if (positions[index] < choices[index].size()) return true;
    positions[index] = 0;
  }
  return false;
}

std::vector<std::vector<std::size_t>> assignment_choices(
    const MappingSolverInput& input) {
  std::vector<std::vector<std::size_t>> choices;
  for (const auto& function : input.problem.functions) {
    std::vector<std::size_t> nodes;
    for (const auto& node_id : function.allowed_nodes) {
      nodes.push_back(detail::find_id_index(input.problem.nodes, node_id));
    }
    choices.push_back(std::move(nodes));
  }
  return choices;
}

std::vector<std::vector<std::size_t>> route_choices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment) {
  std::vector<std::vector<std::size_t>> choices;
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    const auto source = detail::find_id_index(input.problem.functions,
                                              edge.source_function_id);
    const auto destination = detail::find_id_index(
        input.problem.functions, edge.destination_function_id);
    std::vector<std::size_t> candidates;
    const auto& available = input.route_candidates[edge_index].candidates;
    for (std::size_t candidate_index = 0;
         candidate_index < available.size(); ++candidate_index) {
      if (available[candidate_index].source_node_index == assignment[source] &&
          available[candidate_index].destination_node_index ==
              assignment[destination]) {
        candidates.push_back(candidate_index);
      }
    }
    choices.push_back(std::move(candidates));
  }
  return choices;
}

std::vector<std::size_t> selected(
    const std::vector<std::vector<std::size_t>>& choices,
    const std::vector<std::size_t>& positions) {
  std::vector<std::size_t> result;
  for (std::size_t index = 0; index < choices.size(); ++index) {
    result.push_back(choices[index][positions[index]]);
  }
  return result;
}

bool has_empty_choice(const std::vector<std::vector<std::size_t>>& choices) {
  for (const auto& choice : choices) {
    if (choice.empty()) return true;
  }
  return false;
}

}

FiniteRouteOracleResult finite_route_mapping_oracle(
    const MappingSolverInput& input, const FiniteRouteOracleLimits limits) {
  FiniteRouteOracleResult result;
  const auto started = std::chrono::steady_clock::now();
  const auto wall_limit_reached = [&result, &started, &limits]() {
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             std::chrono::steady_clock::now() - started)
                             .count();
    if (elapsed > 0) result.wall_elapsed_ns = static_cast<std::uint64_t>(elapsed);
    result.wall_time_limit_reached =
        result.wall_elapsed_ns >= limits.maximum_wall_time_ns;
    return result.wall_time_limit_reached;
  };
  const auto input_check = validate_mapping_solver_input(input);
  if (input_check.status != MappingSolverInputStatus::Ready) {
    result.status = input_check.status ==
                            MappingSolverInputStatus::UnsupportedNumericRange
                        ? FiniteRouteOracleStatus::UnsupportedNumericRange
                        : FiniteRouteOracleStatus::InvalidInput;
    return result;
  }

  const auto assignments = assignment_choices(input);
  std::vector<std::size_t> assignment_positions(assignments.size(), 0);
  bool more_assignments = true;
  while (more_assignments) {
    if (wall_limit_reached()) {
      result.status = FiniteRouteOracleStatus::SearchLimitReached;
      return result;
    }
    if (result.assignment_combinations_evaluated >=
        limits.maximum_assignment_combinations) {
      result.status = FiniteRouteOracleStatus::SearchLimitReached;
      return result;
    }
    ++result.assignment_combinations_evaluated;
    const auto assignment = selected(assignments, assignment_positions);
    const auto routes = route_choices(input, assignment);
    if (!has_empty_choice(routes)) {
      std::vector<std::size_t> route_positions(routes.size(), 0);
      bool more_routes = true;
      while (more_routes) {
        if (wall_limit_reached()) {
          result.status = FiniteRouteOracleStatus::SearchLimitReached;
          return result;
        }
        if (result.route_combinations_evaluated >=
            limits.maximum_route_combinations) {
          result.status = FiniteRouteOracleStatus::SearchLimitReached;
          return result;
        }
        ++result.route_combinations_evaluated;
        const auto candidate = mapping_from_solver_indices(
            input, assignment, selected(routes, route_positions));
        if (candidate.status == SolverCandidateStatus::UnsupportedNumericRange) {
          result.status = FiniteRouteOracleStatus::UnsupportedNumericRange;
          return result;
        }
        if (candidate.status == SolverCandidateStatus::Feasible &&
            (!result.objective.has_value() ||
             candidate.objective->numerator < result.objective->numerator)) {
          result.mapping = candidate.mapping;
          result.objective = candidate.objective;
        }
        more_routes = !routes.empty() && advance(route_positions, routes);
      }
    }
    more_assignments = advance(assignment_positions, assignments);
  }
  result.search_space_complete = true;
  static_cast<void>(wall_limit_reached());
  result.status = result.mapping.has_value()
                      ? FiniteRouteOracleStatus::OptimalWithinCandidates
                      : FiniteRouteOracleStatus::NoFeasibleWithinCandidates;
  return result;
}

}
