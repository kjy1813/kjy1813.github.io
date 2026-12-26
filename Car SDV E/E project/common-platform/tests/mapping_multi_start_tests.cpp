#include "ee/mapping_solver.hpp"
#include "mapping_solver_search_internal.hpp"
#include "mapping_solver_fixtures.hpp"

#include <iostream>
#include <limits>
#include <vector>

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

ScenarioAwareSearchLimits limits(const std::uint64_t evaluations,
                                 const std::uint64_t wall_time_ns) {
  return {evaluations, 100, wall_time_ns};
}

ScenarioAwareSearchStart alternate_start() {
  return {{0, 1, 0, 2}};
}

ScenarioAwareMultiStartConfig balanced_config(
    std::vector<ScenarioAwareSearchStart> starts) {
  return {std::move(starts), ScenarioAwareMultiStartAllocation::Balanced};
}

void test_single_total_evaluation_budget_is_shared_across_starts() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const ScenarioAwareMultiStartConfig config{{alternate_start()}};
  const auto result = scenario_aware_multi_start_search(
      input, limits(13, 60'000'000'000), config);

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.starts_attempted == 2 && result.starts_completed == 1 &&
            result.candidate_evaluations == 13 &&
            result.candidate_evaluations <=
                limits(13, 60'000'000'000).maximum_candidate_evaluations,
        "multi-start shares one candidate-evaluation budget");
}

void test_exact_first_start_budget_blocks_next_start() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, limits(10, 60'000'000'000), {{alternate_start()}});

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.starts_attempted == 1 && result.starts_completed == 1 &&
            result.candidate_evaluations == 10 && result.mapping.has_value() &&
            result.validation->feasible(),
        "exact first-start budget prevents a partial additional start");
}

void test_best_incumbent_is_monotonic_and_authoritatively_reconstructed() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto baseline = scenario_aware_local_search(
      input, limits(1'000, 60'000'000'000));
  const auto result = scenario_aware_multi_start_search(
      input, limits(1'000, 60'000'000'000), {{alternate_start()}});
  const auto repeated = scenario_aware_multi_start_search(
      input, limits(1'000, 60'000'000'000), {{alternate_start()}});
  const auto reconstructed = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);

  check(result.objective.has_value() && baseline.objective.has_value() &&
            result.objective->numerator <= baseline.objective->numerator,
        "additional starts never replace an incumbent with a worse objective");
  check(result.assignment_node_indices == repeated.assignment_node_indices &&
            result.route_candidate_indices ==
                repeated.route_candidate_indices &&
            result.objective->numerator == repeated.objective->numerator &&
            result.candidate_evaluations == repeated.candidate_evaluations &&
            result.winning_start_index == repeated.winning_start_index,
        "multi-start order and winner are deterministic without wall pressure");
  check(result.mapping.has_value() && result.validation.has_value() &&
            result.validation->feasible() && reconstructed.mapping.has_value() &&
            reconstructed.validation->feasible() &&
            reconstructed.objective->numerator == result.objective->numerator &&
            reconstructed.objective->denominator ==
                result.objective->denominator &&
            mapping_solver_test::assigned_node(*reconstructed.mapping, "X") ==
                mapping_solver_test::assigned_node(*result.mapping, "X"),
        "multi-start returns exact authoritative mapping routes and objective");
}

void test_profile_finalization_uses_winning_start_baseline() {
  ScenarioAwareSearchResult result;
  result.profile.emplace();
  result.profile->start_profiles.resize(2);
  result.profile->start_profiles[0].initial_objective.emplace();
  result.profile->start_profiles[0].initial_objective->numerator = 100;
  result.profile->start_profiles[0].initial_objective->denominator = 1;
  result.profile->start_profiles[1].initial_objective.emplace();
  result.profile->start_profiles[1].initial_objective->numerator = 80;
  result.profile->start_profiles[1].initial_objective->denominator = 1;
  result.objective.emplace();
  result.objective->numerator = 60;
  result.objective->denominator = 1;
  result.winning_start_index = 1;

  detail::finalize_search_profile_objective(result);

  check(result.profile->initial_objective_numerator == 80 &&
            result.profile->initial_objective_denominator == 1 &&
            result.profile->objective_improvement_numerator == 20,
        "profile finalization uses the winning start baseline");
}

void test_wall_timeout_retains_a_completed_feasible_incumbent() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, limits(1'000, 0), {{alternate_start()}});

  check(result.status == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            result.wall_time_limit_reached && result.mapping.has_value() &&
            result.validation.has_value() && result.validation->feasible() &&
            result.candidate_evaluations == 1 &&
            result.starts_attempted == 1 && result.starts_completed == 0,
        "multi-start wall timeout retains a completed feasible incumbent");
}

void test_empty_multi_start_config_matches_original_policy() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::RobustWorst);
  const auto original = scenario_aware_local_search(
      input, limits(1'000, 60'000'000'000));
  const auto opted_out = scenario_aware_multi_start_search(
      input, limits(1'000, 60'000'000'000), {});

  check(original.status == opted_out.status &&
            original.assignment_node_indices ==
                opted_out.assignment_node_indices &&
            original.route_candidate_indices ==
                opted_out.route_candidate_indices &&
            original.objective->numerator == opted_out.objective->numerator &&
            original.objective->denominator == opted_out.objective->denominator &&
            original.candidate_evaluations == opted_out.candidate_evaluations &&
            original.local_search_iterations ==
                opted_out.local_search_iterations,
        "empty multi-start configuration is exactly the original policy");
}

void test_balanced_policy_reserves_a_quota_for_the_second_start() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {10, 4, 60'000'000'000},
      balanced_config({alternate_start()}));

  check(result.starts_attempted == 2 && result.start_telemetry.size() == 2 &&
            result.start_telemetry[0].candidate_evaluation_quota == 5 &&
            result.start_telemetry[1].candidate_evaluation_quota == 5 &&
            result.start_telemetry[1].candidate_evaluations > 0 &&
            result.candidate_evaluations <= 10,
        "balanced multi-start reserves evaluation quota for the second start");
}

void test_balanced_quotas_sum_to_global_caps() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {13, 5, 60'000'000'000},
      balanced_config({alternate_start(), alternate_start()}));
  std::uint64_t evaluation_quotas = 0;
  std::uint64_t iteration_quotas = 0;
  for (const auto& start : result.start_telemetry) {
    evaluation_quotas += start.candidate_evaluation_quota;
    iteration_quotas += start.local_search_iteration_quota;
  }

  check(evaluation_quotas == 13 && iteration_quotas == 5 &&
            result.candidate_evaluations <= 13 &&
            result.local_search_iterations <= 5,
        "balanced per-start quotas total the global evaluation and iteration caps");
}

void test_balanced_infeasible_start_does_not_block_later_start() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.nodes[0].memory_capacity_bytes = 1;
  const ScenarioAwareSearchStart infeasible{{0, 1, 0, 2}};
  const ScenarioAwareSearchStart feasible{{0, 1, 1, 2}};
  const auto result = scenario_aware_multi_start_search(
      input, {60, 6, 60'000'000'000},
      balanced_config({infeasible, feasible}));

  check(result.start_telemetry.size() == 3 &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate &&
            !result.start_telemetry[1].objective.has_value() &&
            result.start_telemetry[2].initialization_completed &&
            result.start_telemetry[2].objective.has_value() &&
            result.mapping.has_value() && result.validation->feasible(),
        "balanced multi-start records and skips an infeasible explicit start");
}

void test_balanced_partial_scan_is_not_locally_optimal() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {6, 2, 60'000'000'000},
      balanced_config({alternate_start()}));

  check(result.start_telemetry.size() == 2 &&
            result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            !result.locally_optimal &&
            result.start_telemetry[1].initialization_completed &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::SearchLimitReached &&
            !result.start_telemetry[1].locally_optimal &&
            result.start_telemetry[1].objective.has_value(),
        "a quota-truncated neighbor scan is recorded as non-optimal");
}

void test_balanced_policy_uses_one_shared_zero_deadline() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {100, 100, 0}, balanced_config({alternate_start()}));

  check(result.status == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            result.wall_time_limit_reached && result.starts_attempted == 1 &&
            result.start_telemetry.size() == 1 &&
            result.start_telemetry[0].termination ==
                ScenarioAwareSearchStatus::WallTimeLimitReached,
        "balanced starts share one non-resetting wall deadline");
}

void test_incomplete_initialization_does_not_report_initial_objective() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  for (const auto allocation : {ScenarioAwareMultiStartAllocation::Balanced,
                                ScenarioAwareMultiStartAllocation::AdaptiveBalanced}) {
    const ScenarioAwareMultiStartConfig config{{alternate_start()}, allocation};
    const auto result = scenario_aware_multi_start_search(
        input, {100, 100, 0, true}, config);

    check(result.profile.has_value() &&
              result.profile->start_profiles.size() == 1 &&
              result.profile->initial_objective_denominator == 0 &&
              !result.profile->start_profiles[0].initialization_completed &&
              !result.profile->start_profiles[0].initial_objective.has_value() &&
              result.profile->start_profiles[0].objective.has_value(),
          "incomplete initialization retains an incumbent without reporting an initial objective");
  }
}

void test_balanced_status_reducer_preserves_an_earlier_fatal() {
  const auto status = detail::reduce_balanced_search_status(
      {ScenarioAwareSearchStatus::UnsupportedNumericRange,
       ScenarioAwareSearchStatus::CandidateFound},
      false, true);

  check(status == ScenarioAwareSearchStatus::UnsupportedNumericRange,
        "balanced status reduction preserves an earlier fatal outcome");
}

void test_balanced_fatal_status_precedes_wall_timeout() {
  const auto status = detail::reduce_balanced_search_status(
      {ScenarioAwareSearchStatus::InvalidInput,
       ScenarioAwareSearchStatus::WallTimeLimitReached},
      true, true);

  check(status == ScenarioAwareSearchStatus::InvalidInput,
        "balanced fatal status takes precedence over wall timeout");
}

void test_balanced_all_no_route_preserves_no_route_status() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.route_candidates.front().candidates.clear();
  const auto result = scenario_aware_multi_start_search(
      input, limits(100, 60'000'000'000),
      balanced_config({alternate_start()}));

  check(result.status ==
            ScenarioAwareSearchStatus::HeuristicNoRouteCandidate &&
            result.start_telemetry.size() == 2 &&
            result.start_telemetry[0].termination ==
                ScenarioAwareSearchStatus::HeuristicNoRouteCandidate &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::HeuristicNoRouteCandidate,
        "balanced all-no-route attempts retain the no-route outcome");
}

void test_balanced_out_of_range_start_is_invalid_input() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const ScenarioAwareSearchStart invalid{{0, 1, 99, 2}};
  const auto result = scenario_aware_multi_start_search(
      input, limits(100, 60'000'000'000), balanced_config({invalid}));

  check(result.status == ScenarioAwareSearchStatus::InvalidInput &&
            result.start_telemetry.size() == 2 &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::InvalidInput &&
            result.start_telemetry[1].candidate_evaluations == 0,
        "balanced out-of-range explicit start fails as invalid input");
}

void test_balanced_profile_reconciles_per_start_work() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_multi_start_search(
      input, {20, 6, 60'000'000'000, true},
      balanced_config({alternate_start()}));
  std::uint64_t evaluations = 0;
  std::uint64_t initialization_evaluations = 0;
  std::uint64_t move_evaluations = 0;
  std::uint64_t swap_evaluations = 0;
  std::uint64_t accepted_moves = 0;
  for (const auto& start_profile : result.profile->start_profiles) {
    evaluations += start_profile.candidate_evaluations;
    initialization_evaluations +=
        start_profile.initialization_candidate_evaluations;
    move_evaluations += start_profile.move_candidate_evaluations;
    swap_evaluations += start_profile.swap_candidate_evaluations;
    accepted_moves += start_profile.improving_moves;
  }

  check(result.profile.has_value() &&
            result.profile->start_profiles.size() == 2 &&
            evaluations == result.candidate_evaluations &&
            initialization_evaluations ==
                result.profile->initialization_candidate_evaluations &&
            move_evaluations == result.profile->move_candidate_evaluations &&
            swap_evaluations == result.profile->swap_candidate_evaluations &&
            accepted_moves == result.improving_moves,
        "balanced per-start work and accepted counts reconcile to totals");
  check(result.profile->start_profiles[0].initial_objective.has_value() &&
            result.profile->start_profiles[1].initial_objective.has_value() &&
            result.profile->start_profiles[0].termination ==
                result.start_telemetry[0].termination &&
            result.profile->start_profiles[1].termination ==
                result.start_telemetry[1].termination,
        "balanced starts retain initial objectives and matching termination");
}

void test_profile_timing_aggregation_saturates() {
  ScenarioAwareSearchProfile total;
  ScenarioAwareSearchProfile part;
  total.initialization_elapsed_ns =
      std::numeric_limits<std::uint64_t>::max() - 1;
  part.initialization_elapsed_ns = 2;
  detail::accumulate_search_profile(total, part);

  check(total.initialization_elapsed_ns ==
            std::numeric_limits<std::uint64_t>::max(),
        "profile timing aggregation saturates instead of wrapping");
}

void test_saturated_cumulative_timing_has_unknown_attribution() {
  ScenarioAwareSearchProfile before;
  ScenarioAwareSearchProfile after;
  before.initialization_elapsed_ns =
      std::numeric_limits<std::uint64_t>::max() - 1;
  after.initialization_elapsed_ns =
      std::numeric_limits<std::uint64_t>::max();

  const auto delta = detail::subtract_search_profile(after, before);

  check(delta.initialization_elapsed_ns ==
                std::numeric_limits<std::uint64_t>::max() &&
            !detail::search_profile_timing_attribution_known(after, before),
        "a saturated cumulative timing delta is explicitly unknown");
}

void test_profile_subtraction_preserves_exact_counter_delta_at_maximum() {
  ScenarioAwareSearchProfile before;
  ScenarioAwareSearchProfile after;
  before.validator_calls = std::numeric_limits<std::uint64_t>::max() - 1;
  after.validator_calls = std::numeric_limits<std::uint64_t>::max();

  const auto delta = detail::subtract_search_profile(after, before);

  check(delta.validator_calls == 1,
        "profile subtraction keeps an exact counter delta at uint64 maximum");
}

}

int main() {
  test_single_total_evaluation_budget_is_shared_across_starts();
  test_exact_first_start_budget_blocks_next_start();
  test_best_incumbent_is_monotonic_and_authoritatively_reconstructed();
  test_profile_finalization_uses_winning_start_baseline();
  test_wall_timeout_retains_a_completed_feasible_incumbent();
  test_empty_multi_start_config_matches_original_policy();
  test_balanced_policy_reserves_a_quota_for_the_second_start();
  test_balanced_quotas_sum_to_global_caps();
  test_balanced_infeasible_start_does_not_block_later_start();
  test_balanced_partial_scan_is_not_locally_optimal();
  test_balanced_policy_uses_one_shared_zero_deadline();
  test_incomplete_initialization_does_not_report_initial_objective();
  test_balanced_status_reducer_preserves_an_earlier_fatal();
  test_balanced_fatal_status_precedes_wall_timeout();
  test_balanced_all_no_route_preserves_no_route_status();
  test_balanced_out_of_range_start_is_invalid_input();
  test_balanced_profile_reconciles_per_start_work();
  test_profile_timing_aggregation_saturates();
  test_saturated_cumulative_timing_has_unknown_attribution();
  test_profile_subtraction_preserves_exact_counter_delta_at_maximum();
  return failures == 0 ? 0 : 1;
}
