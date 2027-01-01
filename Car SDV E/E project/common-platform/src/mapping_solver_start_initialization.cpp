#include "mapping_solver_search_internal.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

std::optional<std::vector<std::size_t>> initial_assignments(
    const MappingSolverInput& input,
    const ScenarioAwareSearchStart& start) {
  if (start.assignment_node_indices.size() != input.problem.functions.size()) {
    return std::nullopt;
  }
  for (const auto node : start.assignment_node_indices) {
    if (node >= input.problem.nodes.size()) return std::nullopt;
  }
  return start.assignment_node_indices;
}

}

InitializedSearchStart initialize_local_search_start(
    const MappingSolverInput& input, const SearchExecution execution,
    const std::optional<ScenarioAwareSearchStart>& start) {
  auto& result = execution.result;
  const auto limits = execution.limits;
  auto& deadline = execution.deadline;
  const auto evaluations_before = result.candidate_evaluations;
  ProfileElapsedTimer timer(result.profile.has_value()
                                ? &result.profile->initialization_elapsed_ns
                                : nullptr);
  const auto missing_routes_before =
      result.assignments_without_route_candidates;
  SearchAssignmentEvaluation initialization;
  if (start.has_value()) {
    const auto assignments = initial_assignments(input, *start);
    if (!assignments.has_value()) return {{}, false};
    initialization = evaluate_search_assignment(input, *assignments, limits,
                                                deadline, result);
  } else {
    initialization = construct_search_candidate(input, limits, deadline, result);
  }
  if (result.profile.has_value()) {
    result.profile->initialization_candidate_evaluations +=
        result.candidate_evaluations - evaluations_before;
  }
  if (initialization.status != SearchEvaluationStatus::Complete) {
    return {{map_search_evaluation_status(initialization.status),
             std::move(initialization.best), false},
            false};
  }
  if (!initialization.best.has_value()) {
    return {{heuristic_failure_status(result, evaluations_before,
                                      missing_routes_before),
             std::nullopt, false},
            false};
  }
  if (result.profile.has_value()) {
    if (execution.record_profile_baseline) {
      result.profile->initial_objective_numerator =
          initialization.best->candidate.objective->numerator;
      result.profile->initial_objective_denominator =
          initialization.best->candidate.objective->denominator;
    }
  }
  return {{ScenarioAwareSearchStatus::CandidateFound,
           std::move(initialization.best), false},
          true};
}

SearchStartOutcome run_local_search_start(
    const MappingSolverInput& input, const SearchExecution execution,
    const std::optional<ScenarioAwareSearchStart>& start) {
  auto initialized = initialize_local_search_start(input, execution, start);
  if (!initialized.initialization_completed ||
      !initialized.outcome.incumbent.has_value()) {
    return std::move(initialized.outcome);
  }
  const auto initial_objective = execution.result.profile.has_value()
                                     ? initialized.outcome.incumbent
                                           ->candidate.objective
                                     : std::optional<
                                           MappingSolverObjectiveValue>{};
  auto outcome = improve_local_search_start(
      input, execution, std::move(*initialized.outcome.incumbent));
  outcome.initial_objective = initial_objective;
  return outcome;
}

}
