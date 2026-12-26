#include "mapping_solver_internal.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_search_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <chrono>
#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

enum class NeighborKind { Move, Swap, ThreeFunctionMove };

}

SearchStartOutcome improve_local_search_start(
    const MappingSolverInput& input, const SearchExecution execution,
    SearchCandidate incumbent_value) {
  auto& result = execution.result;
  const auto limits = execution.limits;
  auto& deadline = execution.deadline;
  ProfileElapsedTimer improvement_timer(
      result.profile.has_value() ? &result.profile->improvement_elapsed_ns
                                 : nullptr);
  auto assignments = incumbent_value.assignments;
  std::optional<SearchCandidate> incumbent{std::move(incumbent_value)};
  std::optional<IncrementalObjectiveState> objective_state;
  if (limits.incremental_objective_enabled) {
    if (result.profile.has_value()) {
      ++result.profile->incremental_objective_initializations;
    }
    {
      ProfileElapsedTimer timer(
          result.profile.has_value()
              ? &result.profile->incremental_objective_initialization_elapsed_ns
              : nullptr);
      objective_state = IncrementalObjectiveState::create(input, *incumbent);
    }
    if (!objective_state.has_value()) {
      return {ScenarioAwareSearchStatus::UnsupportedNumericRange,
              std::move(incumbent), false};
    }
    if (observe_search_deadline(deadline, result)) {
      return {ScenarioAwareSearchStatus::WallTimeLimitReached,
              std::move(incumbent), false};
    }
  }

  while (true) {
    if (result.local_search_iterations >=
        limits.maximum_local_search_iterations) {
      return {ScenarioAwareSearchStatus::SearchLimitReached,
              std::move(incumbent), false};
    }
    std::optional<SearchCandidate> best_neighbor;
    auto best_kind = NeighborKind::Move;
    {
      ProfileElapsedTimer timer(result.profile.has_value()
                                    ? &result.profile->move_elapsed_ns
                                    : nullptr);
      for (std::size_t function_index = 0;
           function_index < assignments.size(); ++function_index) {
        for (const auto& node_id :
             input.problem.functions[function_index].allowed_nodes) {
          if (result.profile.has_value()) {
            ++result.profile->move_neighbors_examined;
          }
          auto neighbor = assignments;
          neighbor[function_index] =
              find_id_index(input.problem.nodes, node_id);
          if (neighbor[function_index] == assignments[function_index]) continue;
          const auto evaluations_before = result.candidate_evaluations;
          if (result.profile.has_value()) {
            ++result.profile->move_assignments_considered;
          }
          auto evaluation = evaluate_search_assignment(
              input, neighbor, limits, deadline, result,
              objective_state.has_value() ? &*objective_state : nullptr);
          if (result.profile.has_value()) {
            result.profile->move_candidate_evaluations +=
                result.candidate_evaluations - evaluations_before;
          }
          if (evaluation.status != SearchEvaluationStatus::Complete) {
            return {map_search_evaluation_status(evaluation.status),
                    std::move(incumbent), false};
          }
          if (evaluation.best.has_value() &&
              evaluation.best->candidate.objective->numerator <
                  incumbent->candidate.objective->numerator &&
              (!best_neighbor.has_value() ||
               evaluation.best->candidate.objective->numerator <
                   best_neighbor->candidate.objective->numerator)) {
            best_neighbor = std::move(evaluation.best);
            best_kind = NeighborKind::Move;
          }
        }
      }
    }
    {
      ProfileElapsedTimer timer(result.profile.has_value()
                                    ? &result.profile->swap_elapsed_ns
                                    : nullptr);
      for (std::size_t left = 0; left < assignments.size(); ++left) {
        for (std::size_t right = left + 1; right < assignments.size(); ++right) {
          if (result.profile.has_value()) {
            ++result.profile->swap_pairs_examined;
          }
          if (assignments[left] == assignments[right] ||
              !search_node_is_allowed(input, left, assignments[right]) ||
              !search_node_is_allowed(input, right, assignments[left])) {
            continue;
          }
          auto neighbor = assignments;
          std::swap(neighbor[left], neighbor[right]);
          const auto evaluations_before = result.candidate_evaluations;
          if (result.profile.has_value()) {
            ++result.profile->swap_assignments_considered;
          }
          auto evaluation = evaluate_search_assignment(
              input, neighbor, limits, deadline, result,
              objective_state.has_value() ? &*objective_state : nullptr);
          if (result.profile.has_value()) {
            result.profile->swap_candidate_evaluations +=
                result.candidate_evaluations - evaluations_before;
          }
          if (evaluation.status != SearchEvaluationStatus::Complete) {
            return {map_search_evaluation_status(evaluation.status),
                    std::move(incumbent), false};
          }
          if (evaluation.best.has_value() &&
              evaluation.best->candidate.objective->numerator <
                  incumbent->candidate.objective->numerator &&
              (!best_neighbor.has_value() ||
               evaluation.best->candidate.objective->numerator <
                   best_neighbor->candidate.objective->numerator)) {
            best_neighbor = std::move(evaluation.best);
            best_kind = NeighborKind::Swap;
          }
        }
      }
    }
    if (limits.maximum_three_function_move_combinations > 0) {
      ProfileElapsedTimer timer(
          result.profile.has_value()
              ? &result.profile->three_function_move_elapsed_ns
              : nullptr);
      for (std::size_t first = 0; first < assignments.size(); ++first) {
        for (std::size_t second = first + 1; second < assignments.size();
             ++second) {
          for (std::size_t third = second + 1; third < assignments.size();
               ++third) {
            for (const auto& first_node_id :
                 input.problem.functions[first].allowed_nodes) {
              const auto first_node =
                  find_id_index(input.problem.nodes, first_node_id);
              if (first_node == assignments[first]) continue;
              for (const auto& second_node_id :
                   input.problem.functions[second].allowed_nodes) {
                const auto second_node =
                    find_id_index(input.problem.nodes, second_node_id);
                if (second_node == assignments[second]) continue;
                for (const auto& third_node_id :
                     input.problem.functions[third].allowed_nodes) {
                  const auto third_node =
                      find_id_index(input.problem.nodes, third_node_id);
                  if (third_node == assignments[third]) continue;
                  if (execution.budget
                          .three_function_move_combinations_examined >=
                      limits.maximum_three_function_move_combinations) {
                    return {ScenarioAwareSearchStatus::SearchLimitReached,
                            std::move(incumbent), false};
                  }
                  ++execution.budget
                        .three_function_move_combinations_examined;
                  ++result.three_function_move_combinations_examined;
                  if (result.profile.has_value()) {
                    ++result.profile
                          ->three_function_move_combinations_examined;
                  }
                  auto neighbor = assignments;
                  neighbor[first] = first_node;
                  neighbor[second] = second_node;
                  neighbor[third] = third_node;
                  const auto evaluations_before = result.candidate_evaluations;
                  auto evaluation = evaluate_search_assignment(
                      input, neighbor, limits, deadline, result,
                      objective_state.has_value() ? &*objective_state
                                                  : nullptr);
                  if (result.profile.has_value()) {
                    result.profile
                        ->three_function_move_candidate_evaluations +=
                        result.candidate_evaluations - evaluations_before;
                  }
                  if (evaluation.status != SearchEvaluationStatus::Complete) {
                    return {map_search_evaluation_status(evaluation.status),
                            std::move(incumbent), false};
                  }
                  if (evaluation.best.has_value() &&
                      evaluation.best->candidate.objective->numerator <
                          incumbent->candidate.objective->numerator &&
                      (!best_neighbor.has_value() ||
                       evaluation.best->candidate.objective->numerator <
                           best_neighbor->candidate.objective->numerator)) {
                    best_neighbor = std::move(evaluation.best);
                    best_kind = NeighborKind::ThreeFunctionMove;
                  }
                }
              }
            }
          }
        }
      }
    }
    ++result.local_search_iterations;
    if (!best_neighbor.has_value()) {
      return {ScenarioAwareSearchStatus::CandidateFound,
              std::move(incumbent), true};
    }
    incumbent = std::move(best_neighbor);
    assignments = incumbent->assignments;
    if (objective_state.has_value() &&
        !objective_state->commit(incumbent->assignments, incumbent->routes)) {
      return {ScenarioAwareSearchStatus::UnsupportedNumericRange,
              std::move(incumbent), false};
    }
    switch (best_kind) {
      case NeighborKind::Move:
        ++result.improving_moves;
        break;
      case NeighborKind::Swap:
        ++result.improving_swaps;
        break;
      case NeighborKind::ThreeFunctionMove:
        ++result.improving_three_function_moves;
        break;
    }
  }
}

}
