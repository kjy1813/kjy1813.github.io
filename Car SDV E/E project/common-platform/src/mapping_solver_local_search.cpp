#include "mapping_solver_internal.hpp"
#include "mapping_solver_search_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee {
namespace {

std::optional<std::vector<std::size_t>> initial_assignments(
    const MappingSolverInput& input,
    const ScenarioAwareSearchStart& start) {
  if (start.assignment_node_indices.size() != input.problem.functions.size()) {
    return std::nullopt;
  }
  return start.assignment_node_indices;
}

}

ScenarioAwareSearchResult scenario_aware_local_search(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    const std::optional<ScenarioAwareSearchStart> start) {
  ScenarioAwareSearchResult result;
  const auto input_check = validate_mapping_solver_input(input);
  if (input_check.status != MappingSolverInputStatus::Ready) {
    result.status = input_check.status ==
                            MappingSolverInputStatus::UnsupportedNumericRange
                        ? ScenarioAwareSearchStatus::UnsupportedNumericRange
                        : ScenarioAwareSearchStatus::InvalidInput;
    return result;
  }
  detail::SearchDeadline deadline(limits.maximum_wall_time_ns);
  std::optional<std::vector<std::size_t>> assignments;
  std::optional<detail::SearchCandidate> incumbent;
  if (start.has_value()) {
    assignments = initial_assignments(input, *start);
    if (!assignments.has_value()) return result;
    const auto before_evaluations = result.candidate_evaluations;
    const auto before_missing = result.assignments_without_route_candidates;
    auto evaluation = detail::evaluate_search_assignment(
        input, *assignments, limits, deadline, result);
    if (evaluation.status != detail::SearchEvaluationStatus::Complete) {
      if (evaluation.best.has_value()) {
        detail::retain_search_candidate(result, *evaluation.best);
      }
      result.status = detail::map_search_evaluation_status(evaluation.status);
      return result;
    }
    if (!evaluation.best.has_value()) {
      result.status = detail::heuristic_failure_status(
          result, before_evaluations, before_missing);
      return result;
    }
    incumbent = std::move(evaluation.best);
  } else {
    auto construction = detail::construct_search_candidate(
        input, limits, deadline, result);
    if (construction.status != detail::SearchEvaluationStatus::Complete) {
      if (construction.best.has_value()) {
        detail::retain_search_candidate(result, *construction.best);
      }
      result.status =
          detail::map_search_evaluation_status(construction.status);
      return result;
    }
    if (!construction.best.has_value()) {
      result.status = detail::heuristic_failure_status(result, 0, 0);
      return result;
    }
    incumbent = std::move(construction.best);
    assignments = incumbent->assignments;
  }
  detail::retain_search_candidate(result, *incumbent);

  while (true) {
    if (result.local_search_iterations >=
        limits.maximum_local_search_iterations) {
      result.status = ScenarioAwareSearchStatus::SearchLimitReached;
      return result;
    }
    std::optional<detail::SearchCandidate> best_neighbor;
    bool best_is_swap = false;
    for (std::size_t function_index = 0;
         function_index < assignments->size(); ++function_index) {
      for (const auto& node_id :
           input.problem.functions[function_index].allowed_nodes) {
        auto neighbor = *assignments;
        neighbor[function_index] =
            detail::find_id_index(input.problem.nodes, node_id);
        if (neighbor[function_index] == (*assignments)[function_index]) continue;
        auto evaluation = detail::evaluate_search_assignment(
            input, neighbor, limits, deadline, result);
        if (evaluation.status != detail::SearchEvaluationStatus::Complete) {
          result.status =
              detail::map_search_evaluation_status(evaluation.status);
          return result;
        }
        if (evaluation.best.has_value() &&
            evaluation.best->candidate.objective->numerator <
                incumbent->candidate.objective->numerator &&
            (!best_neighbor.has_value() ||
             evaluation.best->candidate.objective->numerator <
                 best_neighbor->candidate.objective->numerator)) {
          best_neighbor = std::move(evaluation.best);
          best_is_swap = false;
        }
      }
    }
    for (std::size_t left = 0; left < assignments->size(); ++left) {
      for (std::size_t right = left + 1; right < assignments->size(); ++right) {
        if ((*assignments)[left] == (*assignments)[right] ||
            !detail::search_node_is_allowed(input, left,
                                            (*assignments)[right]) ||
            !detail::search_node_is_allowed(input, right,
                                            (*assignments)[left])) {
          continue;
        }
        auto neighbor = *assignments;
        std::swap(neighbor[left], neighbor[right]);
        auto evaluation = detail::evaluate_search_assignment(
            input, neighbor, limits, deadline, result);
        if (evaluation.status != detail::SearchEvaluationStatus::Complete) {
          result.status =
              detail::map_search_evaluation_status(evaluation.status);
          return result;
        }
        if (evaluation.best.has_value() &&
            evaluation.best->candidate.objective->numerator <
                incumbent->candidate.objective->numerator &&
            (!best_neighbor.has_value() ||
             evaluation.best->candidate.objective->numerator <
                 best_neighbor->candidate.objective->numerator)) {
          best_neighbor = std::move(evaluation.best);
          best_is_swap = true;
        }
      }
    }
    ++result.local_search_iterations;
    if (!best_neighbor.has_value()) {
      result.status = ScenarioAwareSearchStatus::CandidateFound;
      result.locally_optimal = true;
      return result;
    }
    incumbent = std::move(best_neighbor);
    *assignments = incumbent->assignments;
    detail::retain_search_candidate(result, *incumbent);
    if (best_is_swap) {
      ++result.improving_swaps;
    } else {
      ++result.improving_moves;
    }
  }
}

}
