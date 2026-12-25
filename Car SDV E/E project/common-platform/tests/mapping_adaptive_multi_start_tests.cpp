#include "ee/mapping_solver.hpp"
#include "mapping_solver_fixtures.hpp"

#include <cstdint>
#include <iostream>

namespace {

using namespace zonalsdv::ee;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

ScenarioAwareMultiStartConfig config(
    const ScenarioAwareMultiStartAllocation allocation) {
  return {{{{0, 1, 0, 2}}}, allocation};
}

void test_adaptive_reclaims_unused_first_quota_for_earliest_best_start() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000},
      config(ScenarioAwareMultiStartAllocation::AdaptiveBalanced));

  const auto& leader = result.start_telemetry[0];
  const auto& other = result.start_telemetry[1];
  check(result.winning_start_index == 0 && leader.reinitializations == 1 &&
            other.reinitializations == 0,
        "adaptive policy selects the earliest best start for reinitialization");
  check(
            leader.redistributed_candidate_evaluation_quota == 5 &&
                leader.redistributed_local_search_iteration_quota == 3,
        "adaptive policy reallocates all unused first-quota capacity");
  check(leader.redistributed_candidate_evaluations > 0 &&
            leader.redistributed_candidate_evaluations <=
                leader.redistributed_candidate_evaluation_quota &&
            leader.redistributed_local_search_iterations <=
                leader.redistributed_local_search_iteration_quota &&
            leader.first_quota_termination ==
                ScenarioAwareSearchStatus::CandidateFound,
        "adaptive policy accounts actual redistributed restart work");
}

void test_adaptive_never_exceeds_global_budgets_or_loses_incumbent() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000},
      config(ScenarioAwareMultiStartAllocation::AdaptiveBalanced));
  const auto reconstructed = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);
  std::uint64_t evaluations = 0;
  std::uint64_t iterations = 0;
  std::uint64_t evaluation_quotas = 0;
  std::uint64_t iteration_quotas = 0;
  for (const auto& start : result.start_telemetry) {
    evaluations += start.candidate_evaluations;
    iterations += start.local_search_iterations;
    evaluation_quotas += start.candidate_evaluation_quota;
    iteration_quotas += start.local_search_iteration_quota;
  }

  check(result.candidate_evaluations == evaluations && evaluations == 18 &&
            evaluations <= 20 &&
            result.local_search_iterations == iterations && iterations <= 6 &&
            evaluation_quotas == 20 && iteration_quotas == 6,
        "adaptive policy keeps one candidate and iteration budget");
  check(result.objective.has_value() && result.mapping.has_value() &&
            result.validation.has_value() && result.validation->feasible() &&
            reconstructed.objective.has_value() &&
            reconstructed.objective->numerator == result.objective->numerator &&
            result.start_telemetry[0].initial_objective.has_value() &&
            result.start_telemetry[0].objective.has_value() &&
            result.start_telemetry[0].objective->numerator <=
                result.start_telemetry[0].initial_objective->numerator,
        "adaptive restart retains an authoritative non-stale incumbent");
}

void test_balanced_default_does_not_redistribute() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto balanced = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000},
      config(ScenarioAwareMultiStartAllocation::Balanced));

  check(balanced.candidate_evaluations == 15 &&
            balanced.start_telemetry.size() == 2 &&
            balanced.start_telemetry[0].reinitializations == 0 &&
            balanced.start_telemetry[1].reinitializations == 0 &&
            balanced.start_telemetry[0]
                    .redistributed_candidate_evaluation_quota == 0 &&
            balanced.start_telemetry[1]
                    .redistributed_candidate_evaluation_quota == 0,
        "balanced policy remains fixed-quota and unchanged by adaptive mode");
}

void test_adaptive_profile_uses_winning_start_baseline() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000, true},
      config(ScenarioAwareMultiStartAllocation::AdaptiveBalanced));

  check(result.profile.has_value() && result.objective.has_value() &&
            result.start_telemetry[0].initial_objective.has_value() &&
            result.profile->initial_objective_numerator ==
                result.start_telemetry[0].initial_objective->numerator &&
            result.profile->objective_improvement_numerator ==
                result.profile->initial_objective_numerator -
                    result.objective->numerator,
        "adaptive profile reports the winning start's initial and final objective");
}

void test_adaptive_uses_one_zero_deadline() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {100, 100, 0},
      config(ScenarioAwareMultiStartAllocation::AdaptiveBalanced));

  check(result.status == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            result.wall_time_limit_reached && result.starts_attempted == 1 &&
            result.start_telemetry.size() == 1 &&
            result.start_telemetry[0].reinitializations == 0,
        "adaptive starts share one zero wall deadline without redistribution");
}

void test_adaptive_invalid_start_cannot_leak_or_restart_incumbent() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const ScenarioAwareMultiStartConfig invalid{
      {ScenarioAwareSearchStart{{0, 1, 99, 2}}},
      ScenarioAwareMultiStartAllocation::AdaptiveBalanced};
  const auto result = scenario_aware_multi_start_search(
      input, {100, 100, 60'000'000'000}, invalid);

  check(result.status == ScenarioAwareSearchStatus::InvalidInput &&
            result.start_telemetry.size() == 2 &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::InvalidInput &&
            result.start_telemetry[1].candidate_evaluations == 0 &&
            result.start_telemetry[0].reinitializations == 0 &&
            result.mapping.has_value() && result.validation->feasible(),
        "adaptive invalid start preserves but never restarts prior incumbent");
}

void test_adaptive_profile_separates_first_quota_and_redistribution() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000, true},
      config(ScenarioAwareMultiStartAllocation::AdaptiveBalanced));
  const auto& leader = result.profile->start_profiles[*result.winning_start_index];

  check(result.profile.has_value() &&
            result.profile->start_profiles.size() == 2 &&
            leader.redistribution_elapsed_ns <= leader.elapsed_ns &&
            leader.first_quota_elapsed_ns <= leader.elapsed_ns &&
            result.profile->redistribution_elapsed_ns ==
                leader.redistribution_elapsed_ns &&
            result.profile->first_quota_elapsed_ns >=
                leader.first_quota_elapsed_ns,
        "adaptive profile nests first-quota and redistribution timings");
  check(leader.candidate_evaluations ==
                result.start_telemetry[*result.winning_start_index]
                    .candidate_evaluations &&
            leader.local_search_iterations ==
                result.start_telemetry[*result.winning_start_index]
                    .local_search_iterations &&
            leader.initial_objective.has_value() && leader.objective.has_value(),
        "adaptive winner profile records actual work and objective trajectory");
}

}

int main() {
  test_adaptive_reclaims_unused_first_quota_for_earliest_best_start();
  test_adaptive_never_exceeds_global_budgets_or_loses_incumbent();
  test_balanced_default_does_not_redistribute();
  test_adaptive_profile_uses_winning_start_baseline();
  test_adaptive_uses_one_zero_deadline();
  test_adaptive_invalid_start_cannot_leak_or_restart_incumbent();
  test_adaptive_profile_separates_first_quota_and_redistribution();
  return failures == 0 ? 0 : 1;
}
