#include "mapping_solver_search_internal.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

struct AdaptiveStartState {
  ScenarioAwareSearchResult result;
  std::optional<SearchCandidate> incumbent;
  std::optional<MappingSolverObjectiveValue> initial_objective;
  ScenarioAwareSearchStatus termination{ScenarioAwareSearchStatus::InvalidInput};
  ScenarioAwareSearchStatus first_quota_termination{ScenarioAwareSearchStatus::InvalidInput};
  std::uint64_t evaluation_quota{}, iteration_quota{};
  std::uint64_t first_evaluations{}, first_iterations{};
  std::uint64_t redistributed_evaluation_quota{};
  std::uint64_t redistributed_iteration_quota{};
  std::uint64_t redistributed_evaluations{}, redistributed_iterations{};
  std::uint64_t first_quota_elapsed_ns{}, redistribution_elapsed_ns{};
  std::uint64_t reinitializations{};
  bool initialization_completed{}, locally_optimal{};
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

bool fatal(const ScenarioAwareSearchStatus status) {
  return status == ScenarioAwareSearchStatus::WallTimeLimitReached ||
         status == ScenarioAwareSearchStatus::InvalidInput ||
         status == ScenarioAwareSearchStatus::UnsupportedNumericRange;
}

bool completed(const AdaptiveStartState& state) {
  return state.termination ==
             ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate ||
         state.termination == ScenarioAwareSearchStatus::HeuristicNoRouteCandidate ||
         (state.termination == ScenarioAwareSearchStatus::CandidateFound &&
          state.locally_optimal);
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

}

ScenarioAwareSearchResult run_adaptive_multi_start_search(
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
  std::vector<AdaptiveStartState> states;
  std::optional<SearchCandidate> best;
  std::optional<std::size_t> leader;
  bool stopped = false;
  for (std::size_t index = 0; index < count && !stopped; ++index) {
    AdaptiveStartState state;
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
    if (state.incumbent.has_value()) {
      if (state.initialization_completed) {
        state.initial_objective = state.incumbent->candidate.objective;
      }
      if (better(*state.incumbent, best)) {
        best = *state.incumbent;
        leader = index;
      }
    }
    stopped = fatal(state.termination);
    states.push_back(std::move(state));
  }

  for (std::size_t index = 0; index < states.size() && !stopped; ++index) {
    auto& state = states[index];
    if (state.initialization_completed && state.incumbent.has_value()) {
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
        leader = index;
      }
      stopped = fatal(state.termination);
    }
  }
  for (auto& state : states) {
    state.first_evaluations = state.result.candidate_evaluations;
    state.first_iterations = state.result.local_search_iterations;
    state.first_quota_termination = state.termination;
  }

  std::uint64_t used_evaluations = 0;
  std::uint64_t used_iterations = 0;
  for (const auto& state : states) {
    used_evaluations += state.result.candidate_evaluations;
    used_iterations += state.result.local_search_iterations;
  }
  const auto remaining_evaluations =
      limits.maximum_candidate_evaluations - used_evaluations;
  const auto remaining_iterations =
      limits.maximum_local_search_iterations - used_iterations;
  if (!stopped && leader.has_value() && remaining_evaluations > 0 &&
      remaining_iterations > 0) {
    for (auto& state : states) {
      state.evaluation_quota = state.first_evaluations;
      state.iteration_quota = state.first_iterations;
    }
    auto& state = states[*leader];
    state.redistributed_evaluation_quota = remaining_evaluations;
    state.redistributed_iteration_quota = remaining_iterations;
    state.evaluation_quota += remaining_evaluations;
    state.iteration_quota += remaining_iterations;
    ScenarioAwareSearchResult redistributed;
    if (limits.profiling_enabled) redistributed.profile.emplace();
    const ScenarioAwareSearchLimits redistributed_limits{
        remaining_evaluations, remaining_iterations,
        limits.maximum_wall_time_ns, limits.profiling_enabled,
        limits.maximum_three_function_move_combinations,
        limits.incremental_objective_enabled,
        limits.maximum_four_function_move_combinations};
    ++state.reinitializations;
    SearchStartOutcome outcome;
    {
      ProfileElapsedTimer timer(
          redistributed.profile.has_value() ? &state.redistribution_elapsed_ns
                                            : nullptr);
      outcome = run_local_search_start(
          input, {redistributed_limits, deadline, redistributed, budget, false},
          ScenarioAwareSearchStart{state.incumbent->assignments});
    }
    state.redistributed_evaluations = redistributed.candidate_evaluations;
    state.redistributed_iterations = redistributed.local_search_iterations;
    add_result(state.result, redistributed);
    state.termination = outcome.status;
    state.locally_optimal = outcome.locally_optimal;
    if (outcome.incumbent.has_value()) {
      if (better(*outcome.incumbent, state.incumbent)) {
        state.incumbent = *outcome.incumbent;
      }
      if (better(*outcome.incumbent, best)) best = *outcome.incumbent;
    }
  }

  std::vector<ScenarioAwareSearchStatus> statuses;
  for (std::size_t index = 0; index < states.size(); ++index) {
    const auto& state = states[index];
    add_result(result, state.result);
    if (result.profile.has_value() && state.result.profile.has_value()) {
      saturating_add_profile_value(result.profile->first_quota_elapsed_ns,
                                   state.first_quota_elapsed_ns);
      saturating_add_profile_value(result.profile->redistribution_elapsed_ns,
                                   state.redistribution_elapsed_ns);
      auto elapsed_ns = state.first_quota_elapsed_ns;
      saturating_add_profile_value(elapsed_ns,
                                   state.redistribution_elapsed_ns);
      result.profile->start_profiles.push_back(make_start_profile(
          index, state.result, *state.result.profile, true,
          elapsed_ns, state.first_quota_elapsed_ns,
          state.redistribution_elapsed_ns,
          state.termination, state.initialization_completed,
          state.locally_optimal, state.initial_objective,
          state.incumbent.has_value()
              ? state.incumbent->candidate.objective
              : std::optional<MappingSolverObjectiveValue>{}));
    }
    if (completed(state)) ++result.starts_completed;
    statuses.push_back(state.termination);
    result.start_telemetry.push_back(
        {index, state.evaluation_quota, state.iteration_quota,
         state.first_evaluations, state.first_iterations,
         state.first_quota_termination, state.redistributed_evaluation_quota,
         state.redistributed_iteration_quota, state.redistributed_evaluations,
         state.redistributed_iterations, state.reinitializations,
         state.result.candidate_evaluations,
         state.result.local_search_iterations,
          state.result.three_function_move_combinations_examined,
          state.result.four_function_move_combinations_examined,
          state.termination, state.initialization_completed,
         state.locally_optimal, state.initial_objective,
         state.incumbent.has_value()
             ? state.incumbent->candidate.objective
             : std::optional<MappingSolverObjectiveValue>{}});
  }
  result.starts_attempted = states.size();
  const auto wall_reached = observe_search_deadline(deadline, result);
  if (best.has_value()) retain_search_candidate(result, *best);
  result.winning_start_index = leader;
  if (leader.has_value() && result.profile.has_value() &&
      states[*leader].result.profile.has_value()) {
    result.profile->initial_objective_numerator =
        states[*leader].result.profile->initial_objective_numerator;
    result.profile->initial_objective_denominator =
        states[*leader].result.profile->initial_objective_denominator;
    if (result.objective.has_value() && result.profile->initial_objective_numerator >
                                           result.objective->numerator) {
      result.profile->objective_improvement_numerator =
          result.profile->initial_objective_numerator - result.objective->numerator;
    }
  }
  result.status =
      reduce_balanced_search_status(statuses, wall_reached, best.has_value());
  if (result.status == ScenarioAwareSearchStatus::CandidateFound &&
      leader.has_value()) {
    result.locally_optimal = states[*leader].locally_optimal;
  }
  return result;
}

}
