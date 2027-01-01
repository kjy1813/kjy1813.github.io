#include "mapping_solver_search_internal.hpp"

#include "mapping_solver_internal.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <utility>

namespace zonalsdv::ee::detail {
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

std::vector<std::size_t> selected(
    const std::vector<std::vector<std::size_t>>& choices,
    const std::vector<std::size_t>& positions) {
  std::vector<std::size_t> result;
  for (std::size_t index = 0; index < choices.size(); ++index) {
    result.push_back(choices[index][positions[index]]);
  }
  return result;
}

std::vector<std::vector<std::size_t>> compatible_routes(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignments) {
  std::vector<std::vector<std::size_t>> choices;
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    const auto source = find_id_index(input.problem.functions,
                                      edge.source_function_id);
    const auto destination = find_id_index(input.problem.functions,
                                           edge.destination_function_id);
    std::vector<std::size_t> matches;
    const auto& available = input.route_candidates[edge_index].candidates;
    for (std::size_t route_index = 0; route_index < available.size();
         ++route_index) {
      if (available[route_index].source_node_index == assignments[source] &&
          available[route_index].destination_node_index ==
              assignments[destination]) {
        matches.push_back(route_index);
      }
    }
    choices.push_back(std::move(matches));
  }
  return choices;
}

bool has_empty_choice(const std::vector<std::vector<std::size_t>>& choices) {
  return std::any_of(choices.begin(), choices.end(),
                     [](const auto& choice) { return choice.empty(); });
}

}

SearchDeadline::SearchDeadline(const std::uint64_t maximum_wall_time_ns)
    : started_(std::chrono::steady_clock::now()),
      maximum_wall_time_ns_(maximum_wall_time_ns) {}

bool SearchDeadline::observe() {
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now() - started_)
                           .count();
  if (elapsed > 0) elapsed_ns_ = static_cast<std::uint64_t>(elapsed);
  return elapsed_ns_ >= maximum_wall_time_ns_;
}

std::uint64_t SearchDeadline::elapsed_ns() const noexcept {
  return elapsed_ns_;
}

bool observe_search_deadline(SearchDeadline& deadline,
                             ScenarioAwareSearchResult& result) {
  const auto reached = deadline.observe();
  result.wall_elapsed_ns = deadline.elapsed_ns();
  if (reached) result.wall_time_limit_reached = true;
  return reached;
}

SearchAssignmentEvaluation evaluate_search_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignments,
    const ScenarioAwareSearchLimits limits, SearchDeadline& deadline,
    ScenarioAwareSearchResult& result,
    IncrementalObjectiveState* const objective_state) {
  const auto choices = compatible_routes(input, assignments);
  if (has_empty_choice(choices)) {
    ++result.assignments_without_route_candidates;
    return {};
  }

  SearchAssignmentEvaluation evaluation;
  std::vector<std::size_t> positions(choices.size(), 0);
  bool more = true;
  while (more) {
    if (result.candidate_evaluations >=
        limits.maximum_candidate_evaluations) {
      evaluation.status = SearchEvaluationStatus::LimitReached;
      return evaluation;
    }
    auto routes = selected(choices, positions);
    ++result.candidate_evaluations;
    auto candidate = objective_state != nullptr
                         ? mapping_from_solver_indices_incremental_profiled(
                               input, assignments, routes, *objective_state,
                               result.profile.has_value() ? &*result.profile
                                                          : nullptr)
                     : result.profile.has_value()
                         ? mapping_from_solver_indices_profiled(
                               input, assignments, routes, *result.profile)
                         : mapping_from_solver_indices(input, assignments,
                                                       routes);
    if (candidate.status == SolverCandidateStatus::UnsupportedNumericRange) {
      evaluation.status = SearchEvaluationStatus::Unsupported;
      return evaluation;
    }
    if (candidate.status == SolverCandidateStatus::InvalidInput ||
        candidate.status == SolverCandidateStatus::InvalidIndices) {
      evaluation.status = SearchEvaluationStatus::Invalid;
      return evaluation;
    }
    if (candidate.status == SolverCandidateStatus::Infeasible) {
      ++result.infeasible_candidates;
    } else if (candidate.status == SolverCandidateStatus::Feasible &&
               (!evaluation.best.has_value() ||
                candidate.objective->numerator <
                    evaluation.best->candidate.objective->numerator)) {
      evaluation.best = SearchCandidate{assignments, std::move(routes),
                                        std::move(candidate)};
    }
    if (observe_search_deadline(deadline, result)) {
      evaluation.status = SearchEvaluationStatus::WallTimeLimitReached;
      return evaluation;
    }
    more = !choices.empty() && advance(positions, choices);
  }
  return evaluation;
}

void retain_search_candidate(ScenarioAwareSearchResult& result,
                             const SearchCandidate& candidate) {
  result.assignment_node_indices = candidate.assignments;
  result.route_candidate_indices = candidate.routes;
  result.mapping = candidate.candidate.mapping;
  result.validation = candidate.candidate.validation;
  result.objective = candidate.candidate.objective;
}

ScenarioAwareSearchStatus heuristic_failure_status(
    const ScenarioAwareSearchResult& result,
    const std::uint64_t evaluations_before,
    const std::uint64_t missing_routes_before) {
  if (result.candidate_evaluations == evaluations_before &&
      result.assignments_without_route_candidates > missing_routes_before) {
    return ScenarioAwareSearchStatus::HeuristicNoRouteCandidate;
  }
  return ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate;
}

ScenarioAwareSearchStatus map_search_evaluation_status(
    const SearchEvaluationStatus status) {
  return status == SearchEvaluationStatus::LimitReached
             ? ScenarioAwareSearchStatus::SearchLimitReached
         : status == SearchEvaluationStatus::WallTimeLimitReached
             ? ScenarioAwareSearchStatus::WallTimeLimitReached
         : status == SearchEvaluationStatus::Unsupported
             ? ScenarioAwareSearchStatus::UnsupportedNumericRange
             : ScenarioAwareSearchStatus::InvalidInput;
}

bool search_node_is_allowed(const MappingSolverInput& input,
                            const std::size_t function_index,
                            const std::size_t node_index) {
  const auto& allowed = input.problem.functions[function_index].allowed_nodes;
  return std::find(allowed.begin(), allowed.end(),
                   input.problem.nodes[node_index].id) != allowed.end();
}

}
