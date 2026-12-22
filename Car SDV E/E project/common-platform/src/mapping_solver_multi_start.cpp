#include "mapping_solver_search_internal.hpp"

#include <optional>
#include <utility>

namespace zonalsdv::ee {
namespace {

bool is_better(const detail::SearchCandidate& candidate,
               const std::optional<detail::SearchCandidate>& incumbent) {
  return !incumbent.has_value() ||
         candidate.candidate.objective->numerator <
             incumbent->candidate.objective->numerator;
}

struct SearchPlan {
  std::optional<ScenarioAwareSearchStart> primary_start;
  std::vector<ScenarioAwareSearchStart> additional_starts;
};

void finish_result(ScenarioAwareSearchResult& result,
                   const std::optional<detail::SearchCandidate>& incumbent,
                   const bool locally_optimal) {
  if (incumbent.has_value()) {
    detail::retain_search_candidate(result, *incumbent);
  }
  result.locally_optimal =
      result.status == ScenarioAwareSearchStatus::CandidateFound &&
      locally_optimal;
  if (result.profile.has_value() && result.objective.has_value() &&
      result.profile->initial_objective_numerator >
          result.objective->numerator) {
    result.profile->objective_improvement_numerator =
        result.profile->initial_objective_numerator -
        result.objective->numerator;
  }
}

ScenarioAwareSearchResult run_search(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    const SearchPlan& plan) {
  ScenarioAwareSearchResult result;
  if (limits.profiling_enabled) result.profile.emplace();
  const auto input_check = validate_mapping_solver_input(input);
  if (input_check.status != MappingSolverInputStatus::Ready) {
    result.status = input_check.status ==
                            MappingSolverInputStatus::UnsupportedNumericRange
                        ? ScenarioAwareSearchStatus::UnsupportedNumericRange
                        : ScenarioAwareSearchStatus::InvalidInput;
    return result;
  }

  detail::SearchDeadline deadline(limits.maximum_wall_time_ns);
  detail::SearchBudget budget;
  std::optional<detail::SearchCandidate> best;
  bool best_is_locally_optimal = false;
  const auto start_count = plan.additional_starts.size() + 1;
  for (std::size_t start_index = 0; start_index < start_count; ++start_index) {
    if (start_index != 0 &&
        result.candidate_evaluations >= limits.maximum_candidate_evaluations) {
      result.status = ScenarioAwareSearchStatus::SearchLimitReached;
      finish_result(result, best, best_is_locally_optimal);
      return result;
    }
    if (start_index != 0 &&
        result.local_search_iterations >=
            limits.maximum_local_search_iterations) {
      result.status = ScenarioAwareSearchStatus::SearchLimitReached;
      finish_result(result, best, best_is_locally_optimal);
      return result;
    }
    if (start_index != 0 &&
        detail::observe_search_deadline(deadline, result)) {
      result.status = ScenarioAwareSearchStatus::WallTimeLimitReached;
      finish_result(result, best, best_is_locally_optimal);
      return result;
    }

    ++result.starts_attempted;
    const std::optional<ScenarioAwareSearchStart> start =
        start_index == 0
            ? plan.primary_start
            : std::optional<ScenarioAwareSearchStart>{
                  plan.additional_starts[start_index - 1]};
    auto outcome = detail::run_local_search_start(
        input, {limits, deadline, result, budget, start_index == 0}, start);
    if (outcome.incumbent.has_value() && is_better(*outcome.incumbent, best)) {
      best = std::move(outcome.incumbent);
      best_is_locally_optimal = outcome.locally_optimal;
      result.winning_start_index = start_index;
    }
    if (outcome.status == ScenarioAwareSearchStatus::CandidateFound) {
      ++result.starts_completed;
      continue;
    }
    if (outcome.status == ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate ||
        outcome.status == ScenarioAwareSearchStatus::HeuristicNoRouteCandidate) {
      ++result.starts_completed;
      if (start_index + 1 != start_count) continue;
      result.status = best.has_value() ? ScenarioAwareSearchStatus::CandidateFound
                                      : outcome.status;
      finish_result(result, best, best_is_locally_optimal);
      return result;
    }
    result.status = outcome.status;
    finish_result(result, best, best_is_locally_optimal);
    return result;
  }

  result.status = best.has_value()
                      ? ScenarioAwareSearchStatus::CandidateFound
                      : ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate;
  finish_result(result, best, best_is_locally_optimal);
  return result;
}

}

ScenarioAwareSearchResult scenario_aware_multi_start_search(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    const ScenarioAwareMultiStartConfig& config) {
  if (config.allocation == ScenarioAwareMultiStartAllocation::AdaptiveBalanced) {
    return detail::run_adaptive_multi_start_search(input, limits, config);
  }
  if (config.allocation == ScenarioAwareMultiStartAllocation::Balanced) {
    return detail::run_balanced_multi_start_search(input, limits, config);
  }
  return run_search(input, limits, {std::nullopt, config.additional_starts});
}

ScenarioAwareSearchResult scenario_aware_local_search(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    const std::optional<ScenarioAwareSearchStart> start) {
  return run_search(input, limits, {start, {}});
}

}
