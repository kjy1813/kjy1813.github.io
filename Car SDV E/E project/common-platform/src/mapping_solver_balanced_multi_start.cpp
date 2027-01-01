#include "mapping_solver_search_internal.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

struct BalancedStartState {
  ScenarioAwareSearchResult result;
  std::optional<SearchCandidate> incumbent;
  ScenarioAwareSearchStatus termination{ScenarioAwareSearchStatus::InvalidInput};
  std::uint64_t evaluation_quota{};
  std::uint64_t iteration_quota{};
  std::uint64_t first_quota_elapsed_ns{};
  std::optional<MappingSolverObjectiveValue> initial_objective;
  bool initialization_completed{};
  bool locally_optimal{};
};

std::uint64_t quota(const std::uint64_t total, const std::size_t count,
                    const std::size_t index) {
  return total / count + (index < total % count ? 1 : 0);
}

std::optional<ScenarioAwareSearchStart> start_at(
    const ScenarioAwareMultiStartConfig& config, const std::size_t index) {
  if (index == 0) return std::nullopt;
  return config.additional_starts[index - 1];
}

bool better(const SearchCandidate& candidate,
            const std::optional<SearchCandidate>& incumbent) {
  return !incumbent.has_value() ||
         candidate.candidate.objective->numerator <
             incumbent->candidate.objective->numerator;
}

void add_result(ScenarioAwareSearchResult& total,
                const ScenarioAwareSearchResult& part) {
  total.candidate_evaluations += part.candidate_evaluations;
  total.local_search_iterations += part.local_search_iterations;
  total.three_function_move_combinations_examined +=
      part.three_function_move_combinations_examined;
  total.four_function_move_combinations_examined +=
      part.four_function_move_combinations_examined;
  total.improving_moves += part.improving_moves;
  total.improving_swaps += part.improving_swaps;
  total.improving_three_function_moves += part.improving_three_function_moves;
  total.improving_four_function_moves += part.improving_four_function_moves;
  total.infeasible_candidates += part.infeasible_candidates;
  total.assignments_without_route_candidates +=
      part.assignments_without_route_candidates;
  if (total.profile.has_value() && part.profile.has_value()) {
    accumulate_search_profile(*total.profile, *part.profile);
  }
}

bool completed(const BalancedStartState& state) {
  return state.termination ==
             ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate ||
         state.termination ==
             ScenarioAwareSearchStatus::HeuristicNoRouteCandidate ||
         (state.termination == ScenarioAwareSearchStatus::CandidateFound &&
          state.locally_optimal);
}

}

ScenarioAwareSearchStatus reduce_balanced_search_status(
    const std::vector<ScenarioAwareSearchStatus>& statuses,
    const bool wall_reached, const bool has_incumbent) {
  for (const auto status : statuses) {
    if (status == ScenarioAwareSearchStatus::InvalidInput ||
        status == ScenarioAwareSearchStatus::UnsupportedNumericRange) {
      return status;
    }
  }
  if (wall_reached) return ScenarioAwareSearchStatus::WallTimeLimitReached;
  for (const auto status : statuses) {
    if (status == ScenarioAwareSearchStatus::SearchLimitReached) {
      return status;
    }
  }
  if (!statuses.empty() &&
      std::all_of(statuses.begin(), statuses.end(), [](const auto status) {
        return status == ScenarioAwareSearchStatus::HeuristicNoRouteCandidate;
      })) {
    return ScenarioAwareSearchStatus::HeuristicNoRouteCandidate;
  }
  return has_incumbent
             ? ScenarioAwareSearchStatus::CandidateFound
             : ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate;
}

ScenarioAwareSearchResult run_balanced_multi_start_search(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    const ScenarioAwareMultiStartConfig& config) {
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

  const auto count = config.additional_starts.size() + 1;
  SearchDeadline deadline(limits.maximum_wall_time_ns);
  SearchBudget budget;
  std::vector<BalancedStartState> states;
  std::optional<SearchCandidate> best;
  bool stopped = false;
  for (std::size_t index = 0; index < count && !stopped; ++index) {
    BalancedStartState state;
    state.evaluation_quota = quota(limits.maximum_candidate_evaluations,
                                   count, index);
    state.iteration_quota = quota(limits.maximum_local_search_iterations,
                                  count, index);
    if (limits.profiling_enabled) state.result.profile.emplace();
    const ScenarioAwareSearchLimits start_limits{
        state.evaluation_quota, state.iteration_quota,
        limits.maximum_wall_time_ns, limits.profiling_enabled,
        limits.maximum_three_function_move_combinations,
        limits.incremental_objective_enabled,
        limits.maximum_four_function_move_combinations};
    InitializedSearchStart initialized;
    {
      ProfileElapsedTimer timer(
          state.result.profile.has_value() ? &state.first_quota_elapsed_ns
                                           : nullptr);
      initialized = initialize_local_search_start(
          input, {start_limits, deadline, state.result, budget, true},
          start_at(config, index));
    }
    state.initialization_completed = initialized.initialization_completed;
    state.termination = initialized.outcome.status;
    state.incumbent = std::move(initialized.outcome.incumbent);
    if (state.result.profile.has_value() &&
        state.initialization_completed && state.incumbent.has_value()) {
      state.initial_objective = state.incumbent->candidate.objective;
    }
    if (state.incumbent.has_value() && better(*state.incumbent, best)) {
      best = *state.incumbent;
      result.winning_start_index = index;
    }
    stopped = state.termination ==
                  ScenarioAwareSearchStatus::WallTimeLimitReached ||
              state.termination == ScenarioAwareSearchStatus::InvalidInput ||
              state.termination ==
                  ScenarioAwareSearchStatus::UnsupportedNumericRange;
    states.push_back(std::move(state));
  }

  for (std::size_t index = 0; index < states.size() && !stopped; ++index) {
    auto& state = states[index];
    if (!state.initialization_completed || !state.incumbent.has_value()) {
      continue;
    }
    const ScenarioAwareSearchLimits start_limits{
        state.evaluation_quota, state.iteration_quota,
        limits.maximum_wall_time_ns, limits.profiling_enabled,
        limits.maximum_three_function_move_combinations,
        limits.incremental_objective_enabled,
        limits.maximum_four_function_move_combinations};
    SearchStartOutcome outcome;
    {
      ProfileElapsedTimer timer(
          state.result.profile.has_value() ? &state.first_quota_elapsed_ns
                                           : nullptr);
      outcome = improve_local_search_start(
          input, {start_limits, deadline, state.result, budget, true},
          std::move(*state.incumbent));
    }
    state.termination = outcome.status;
    state.locally_optimal = outcome.locally_optimal;
    state.incumbent = std::move(outcome.incumbent);
    if (state.incumbent.has_value() && better(*state.incumbent, best)) {
      best = *state.incumbent;
      result.winning_start_index = index;
    }
    stopped = state.termination ==
                  ScenarioAwareSearchStatus::WallTimeLimitReached ||
              state.termination == ScenarioAwareSearchStatus::InvalidInput ||
              state.termination ==
                  ScenarioAwareSearchStatus::UnsupportedNumericRange;
  }

  std::vector<ScenarioAwareSearchStatus> statuses;
  for (std::size_t index = 0; index < states.size(); ++index) {
    const auto& state = states[index];
    add_result(result, state.result);
    if (result.profile.has_value() && state.result.profile.has_value()) {
      saturating_add_profile_value(result.profile->first_quota_elapsed_ns,
                                   state.first_quota_elapsed_ns);
      result.profile->start_profiles.push_back(make_start_profile(
          index, state.result, *state.result.profile, true,
          state.first_quota_elapsed_ns, state.first_quota_elapsed_ns, 0,
          state.termination,
          state.initialization_completed, state.locally_optimal,
          state.initial_objective,
          state.incumbent.has_value()
              ? state.incumbent->candidate.objective
              : std::optional<MappingSolverObjectiveValue>{}));
    }
    if (completed(state)) ++result.starts_completed;
    statuses.push_back(state.termination);
    ScenarioAwareStartTelemetry telemetry;
    telemetry.start_index = index;
    telemetry.candidate_evaluation_quota = state.evaluation_quota;
    telemetry.local_search_iteration_quota = state.iteration_quota;
    telemetry.first_quota_candidate_evaluations =
        state.result.candidate_evaluations;
    telemetry.first_quota_local_search_iterations =
        state.result.local_search_iterations;
    telemetry.first_quota_termination = state.termination;
    telemetry.candidate_evaluations = state.result.candidate_evaluations;
    telemetry.local_search_iterations = state.result.local_search_iterations;
    telemetry.three_function_move_combinations_examined =
        state.result.three_function_move_combinations_examined;
    telemetry.four_function_move_combinations_examined =
        state.result.four_function_move_combinations_examined;
    telemetry.termination = state.termination;
    telemetry.initialization_completed = state.initialization_completed;
    telemetry.locally_optimal = state.locally_optimal;
    telemetry.objective = state.incumbent.has_value()
                              ? state.incumbent->candidate.objective
                              : std::optional<MappingSolverObjectiveValue>{};
    result.start_telemetry.push_back(std::move(telemetry));
  }
  result.starts_attempted = states.size();
  const auto wall_reached = observe_search_deadline(deadline, result);
  if (best.has_value()) retain_search_candidate(result, *best);
  if (result.winning_start_index.has_value()) {
    const auto& winner = states[*result.winning_start_index];
    if (result.profile.has_value() && winner.result.profile.has_value()) {
      result.profile->initial_objective_numerator =
          winner.result.profile->initial_objective_numerator;
      result.profile->initial_objective_denominator =
          winner.result.profile->initial_objective_denominator;
      if (result.objective.has_value() &&
          result.profile->initial_objective_numerator >
              result.objective->numerator) {
        result.profile->objective_improvement_numerator =
            result.profile->initial_objective_numerator -
            result.objective->numerator;
      }
    }
  }
  result.status =
      reduce_balanced_search_status(statuses, wall_reached, best.has_value());
  if (result.status == ScenarioAwareSearchStatus::CandidateFound &&
      result.winning_start_index.has_value()) {
    result.locally_optimal = states[*result.winning_start_index].locally_optimal;
  }
  return result;
}

}
