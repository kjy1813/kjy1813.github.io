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
  detail::finalize_search_profile_objective(result);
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
    const auto evaluations_before = result.candidate_evaluations;
    const auto iterations_before = result.local_search_iterations;
    const auto cycles_before = result.three_function_move_combinations_examined;
    const auto four_moves_examined_before =
        result.four_function_move_combinations_examined;
    const auto moves_before = result.improving_moves;
    const auto swaps_before = result.improving_swaps;
    const auto three_moves_before = result.improving_three_function_moves;
    const auto four_moves_before = result.improving_four_function_moves;
    std::optional<ScenarioAwareSearchProfile> profile_before;
    if (result.profile.has_value()) profile_before = *result.profile;
    std::uint64_t start_elapsed_ns = 0;
    detail::SearchStartOutcome outcome;
    {
      detail::ProfileElapsedTimer timer(
          result.profile.has_value() ? &start_elapsed_ns : nullptr);
      outcome = detail::run_local_search_start(
          input, {limits, deadline, result, budget, start_index == 0}, start);
    }
    if (result.profile.has_value()) {
      ScenarioAwareSearchResult start_result;
      start_result.candidate_evaluations =
          result.candidate_evaluations - evaluations_before;
      start_result.local_search_iterations =
          result.local_search_iterations - iterations_before;
      start_result.three_function_move_combinations_examined =
          result.three_function_move_combinations_examined - cycles_before;
      start_result.four_function_move_combinations_examined =
          result.four_function_move_combinations_examined -
          four_moves_examined_before;
      start_result.improving_moves = result.improving_moves - moves_before;
      start_result.improving_swaps = result.improving_swaps - swaps_before;
      start_result.improving_three_function_moves =
          result.improving_three_function_moves - three_moves_before;
      start_result.improving_four_function_moves =
          result.improving_four_function_moves - four_moves_before;
      const auto work = detail::subtract_search_profile(
          *result.profile, *profile_before);
      result.profile->start_profiles.push_back(detail::make_start_profile(
          start_index, start_result, work,
          detail::search_profile_timing_attribution_known(*result.profile,
                                                          *profile_before),
          start_elapsed_ns, 0, 0,
          outcome.status, outcome.initial_objective.has_value(),
          outcome.locally_optimal, outcome.initial_objective,
          outcome.incumbent.has_value()
              ? outcome.incumbent->candidate.objective
              : std::optional<MappingSolverObjectiveValue>{}));
    }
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
