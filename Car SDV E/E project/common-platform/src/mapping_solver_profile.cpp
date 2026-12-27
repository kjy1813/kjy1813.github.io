#include "mapping_solver_search_internal.hpp"

#include "mapping_cost_internal.hpp"

#include <limits>

namespace zonalsdv::ee::detail {
namespace {

std::uint64_t exact_difference(const std::uint64_t after,
                               const std::uint64_t before) {
  return after >= before ? after - before : 0;
}

std::uint64_t timing_difference(const std::uint64_t after,
                                const std::uint64_t before) {
  if (after == std::numeric_limits<std::uint64_t>::max()) return after;
  return exact_difference(after, before);
}

bool saturated_after_prior_work(const std::uint64_t after,
                                const std::uint64_t before) {
  return after == std::numeric_limits<std::uint64_t>::max() && before != 0;
}

}

ProfileElapsedTimer::ProfileElapsedTimer(std::uint64_t* const target)
    : target_(target) {
  if (target_ != nullptr) started_ = std::chrono::steady_clock::now();
}

ProfileElapsedTimer::~ProfileElapsedTimer() {
  if (target_ == nullptr) return;
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now() - started_)
                           .count();
  if (elapsed > 0) {
    saturating_add(*target_, static_cast<std::uint64_t>(elapsed));
  }
}

void saturating_add_profile_value(std::uint64_t& target,
                                  const std::uint64_t value) {
  saturating_add(target, value);
}

void accumulate_search_profile(ScenarioAwareSearchProfile& total,
                               const ScenarioAwareSearchProfile& part) {
  total.initialization_candidate_evaluations +=
      part.initialization_candidate_evaluations;
  total.move_neighbors_examined += part.move_neighbors_examined;
  total.move_assignments_considered += part.move_assignments_considered;
  total.move_candidate_evaluations += part.move_candidate_evaluations;
  total.swap_pairs_examined += part.swap_pairs_examined;
  total.swap_assignments_considered += part.swap_assignments_considered;
  total.swap_candidate_evaluations += part.swap_candidate_evaluations;
  total.three_function_move_combinations_examined +=
      part.three_function_move_combinations_examined;
  total.three_function_move_candidate_evaluations +=
      part.three_function_move_candidate_evaluations;
  total.four_function_move_combinations_examined +=
      part.four_function_move_combinations_examined;
  total.four_function_move_candidate_evaluations +=
      part.four_function_move_candidate_evaluations;
  total.validator_calls += part.validator_calls;
  total.objective_calls += part.objective_calls;
  total.incremental_objective_initializations +=
      part.incremental_objective_initializations;
  saturating_add(total.validator_elapsed_ns, part.validator_elapsed_ns);
  saturating_add(total.objective_elapsed_ns, part.objective_elapsed_ns);
  saturating_add(total.candidate_evaluation_elapsed_ns,
                 part.candidate_evaluation_elapsed_ns);
  saturating_add(total.incremental_objective_initialization_elapsed_ns,
                 part.incremental_objective_initialization_elapsed_ns);
  saturating_add(total.initialization_elapsed_ns,
                 part.initialization_elapsed_ns);
  saturating_add(total.improvement_elapsed_ns, part.improvement_elapsed_ns);
  saturating_add(total.move_elapsed_ns, part.move_elapsed_ns);
  saturating_add(total.swap_elapsed_ns, part.swap_elapsed_ns);
  saturating_add(total.three_function_move_elapsed_ns,
                  part.three_function_move_elapsed_ns);
  saturating_add(total.four_function_move_elapsed_ns,
                 part.four_function_move_elapsed_ns);
}

ScenarioAwareSearchProfile subtract_search_profile(
    const ScenarioAwareSearchProfile& after,
    const ScenarioAwareSearchProfile& before) {
  ScenarioAwareSearchProfile result;
  result.initialization_candidate_evaluations = exact_difference(
      after.initialization_candidate_evaluations,
      before.initialization_candidate_evaluations);
  result.move_neighbors_examined = exact_difference(
      after.move_neighbors_examined, before.move_neighbors_examined);
  result.move_assignments_considered = exact_difference(
      after.move_assignments_considered, before.move_assignments_considered);
  result.move_candidate_evaluations = exact_difference(
      after.move_candidate_evaluations, before.move_candidate_evaluations);
  result.swap_pairs_examined =
      exact_difference(after.swap_pairs_examined, before.swap_pairs_examined);
  result.swap_assignments_considered = exact_difference(
      after.swap_assignments_considered, before.swap_assignments_considered);
  result.swap_candidate_evaluations = exact_difference(
      after.swap_candidate_evaluations, before.swap_candidate_evaluations);
  result.three_function_move_combinations_examined = exact_difference(
      after.three_function_move_combinations_examined,
      before.three_function_move_combinations_examined);
  result.three_function_move_candidate_evaluations = exact_difference(
      after.three_function_move_candidate_evaluations,
      before.three_function_move_candidate_evaluations);
  result.four_function_move_combinations_examined = exact_difference(
      after.four_function_move_combinations_examined,
      before.four_function_move_combinations_examined);
  result.four_function_move_candidate_evaluations = exact_difference(
      after.four_function_move_candidate_evaluations,
      before.four_function_move_candidate_evaluations);
  result.validator_calls =
      exact_difference(after.validator_calls, before.validator_calls);
  result.validator_elapsed_ns =
      timing_difference(after.validator_elapsed_ns, before.validator_elapsed_ns);
  result.objective_calls =
      exact_difference(after.objective_calls, before.objective_calls);
  result.objective_elapsed_ns =
      timing_difference(after.objective_elapsed_ns, before.objective_elapsed_ns);
  result.candidate_evaluation_elapsed_ns = timing_difference(
      after.candidate_evaluation_elapsed_ns,
      before.candidate_evaluation_elapsed_ns);
  result.incremental_objective_initializations = exact_difference(
      after.incremental_objective_initializations,
      before.incremental_objective_initializations);
  result.incremental_objective_initialization_elapsed_ns = timing_difference(
      after.incremental_objective_initialization_elapsed_ns,
      before.incremental_objective_initialization_elapsed_ns);
  result.initialization_elapsed_ns = timing_difference(
      after.initialization_elapsed_ns, before.initialization_elapsed_ns);
  result.improvement_elapsed_ns = timing_difference(
      after.improvement_elapsed_ns, before.improvement_elapsed_ns);
  result.move_elapsed_ns = timing_difference(after.move_elapsed_ns,
                                             before.move_elapsed_ns);
  result.swap_elapsed_ns = timing_difference(after.swap_elapsed_ns,
                                             before.swap_elapsed_ns);
  result.three_function_move_elapsed_ns = timing_difference(
      after.three_function_move_elapsed_ns,
      before.three_function_move_elapsed_ns);
  result.four_function_move_elapsed_ns = timing_difference(
      after.four_function_move_elapsed_ns,
      before.four_function_move_elapsed_ns);
  return result;
}

bool search_profile_timing_attribution_known(
    const ScenarioAwareSearchProfile& after,
    const ScenarioAwareSearchProfile& before) {
  return !saturated_after_prior_work(after.validator_elapsed_ns,
                                     before.validator_elapsed_ns) &&
         !saturated_after_prior_work(after.objective_elapsed_ns,
                                     before.objective_elapsed_ns) &&
         !saturated_after_prior_work(
             after.candidate_evaluation_elapsed_ns,
             before.candidate_evaluation_elapsed_ns) &&
         !saturated_after_prior_work(
             after.incremental_objective_initialization_elapsed_ns,
             before.incremental_objective_initialization_elapsed_ns) &&
         !saturated_after_prior_work(after.initialization_elapsed_ns,
                                     before.initialization_elapsed_ns) &&
         !saturated_after_prior_work(after.improvement_elapsed_ns,
                                     before.improvement_elapsed_ns) &&
         !saturated_after_prior_work(after.move_elapsed_ns,
                                     before.move_elapsed_ns) &&
         !saturated_after_prior_work(after.swap_elapsed_ns,
                                     before.swap_elapsed_ns) &&
          !saturated_after_prior_work(after.three_function_move_elapsed_ns,
                                      before.three_function_move_elapsed_ns) &&
          !saturated_after_prior_work(after.four_function_move_elapsed_ns,
                                      before.four_function_move_elapsed_ns);
}

void finalize_search_profile_objective(ScenarioAwareSearchResult& result) {
  if (!result.profile.has_value()) return;
  result.profile->initial_objective_numerator = 0;
  result.profile->initial_objective_denominator = 0;
  result.profile->objective_improvement_numerator = 0;
  if (result.winning_start_index.has_value() &&
      *result.winning_start_index < result.profile->start_profiles.size()) {
    const auto& winner =
        result.profile->start_profiles[*result.winning_start_index];
    if (winner.initial_objective.has_value()) {
      result.profile->initial_objective_numerator =
          winner.initial_objective->numerator;
      result.profile->initial_objective_denominator =
          winner.initial_objective->denominator;
    }
  }
  if (result.objective.has_value() &&
      result.profile->initial_objective_numerator > result.objective->numerator) {
    result.profile->objective_improvement_numerator =
        result.profile->initial_objective_numerator - result.objective->numerator;
  }
}

ScenarioAwareStartProfile make_start_profile(
    const std::size_t start_index, const ScenarioAwareSearchResult& result,
    const ScenarioAwareSearchProfile& work,
    const bool timing_attribution_known,
    const std::uint64_t elapsed_ns,
    const std::uint64_t first_quota_elapsed_ns,
    const std::uint64_t redistribution_elapsed_ns,
    const ScenarioAwareSearchStatus termination,
    const bool initialization_completed, const bool locally_optimal,
    const std::optional<MappingSolverObjectiveValue>& initial_objective,
    const std::optional<MappingSolverObjectiveValue>& objective) {
  ScenarioAwareStartProfile profile;
  profile.start_index = start_index;
  profile.timing_attribution_known = timing_attribution_known;
  profile.elapsed_ns = elapsed_ns;
  profile.first_quota_elapsed_ns = first_quota_elapsed_ns;
  profile.redistribution_elapsed_ns = redistribution_elapsed_ns;
  profile.initialization_elapsed_ns = work.initialization_elapsed_ns;
  profile.improvement_elapsed_ns = work.improvement_elapsed_ns;
  profile.move_elapsed_ns = work.move_elapsed_ns;
  profile.swap_elapsed_ns = work.swap_elapsed_ns;
  profile.three_function_move_elapsed_ns =
      work.three_function_move_elapsed_ns;
  profile.four_function_move_elapsed_ns = work.four_function_move_elapsed_ns;
  profile.candidate_evaluations = result.candidate_evaluations;
  profile.local_search_iterations = result.local_search_iterations;
  profile.three_function_move_combinations_examined =
      result.three_function_move_combinations_examined;
  profile.four_function_move_combinations_examined =
      result.four_function_move_combinations_examined;
  profile.initialization_candidate_evaluations =
      work.initialization_candidate_evaluations;
  profile.move_candidate_evaluations = work.move_candidate_evaluations;
  profile.swap_candidate_evaluations = work.swap_candidate_evaluations;
  profile.three_function_move_candidate_evaluations =
      work.three_function_move_candidate_evaluations;
  profile.four_function_move_candidate_evaluations =
      work.four_function_move_candidate_evaluations;
  profile.improving_moves = result.improving_moves;
  profile.improving_swaps = result.improving_swaps;
  profile.improving_three_function_moves =
      result.improving_three_function_moves;
  profile.improving_four_function_moves = result.improving_four_function_moves;
  profile.termination = termination;
  profile.initialization_completed = initialization_completed;
  profile.locally_optimal = locally_optimal;
  profile.initial_objective = initial_objective;
  profile.objective = objective;
  return profile;
}

}
