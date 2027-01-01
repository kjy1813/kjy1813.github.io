#include "ee/mapping_solver.hpp"
#include "mapping_cycle_trap_fixture.hpp"

#include <iostream>
#include <vector>

namespace {

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::mapping_cycle_trap_fixture;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

ScenarioAwareSearchLimits limits() { return {100, 100, 60'000'000'000}; }

std::uint64_t actual_traffic(const SolverCandidateResult& candidate) {
  if (!candidate.mapping.has_value()) return 0;
  const auto evaluation =
      evaluate_mapping_cost(make_fixture().input.problem, *candidate.mapping);
  if (!evaluation.metrics.has_value()) return 0;
  return evaluation.metrics->scenario_headroom.front()
      .inter_node_bytes_per_second;
}

void test_diagnostic_fixture_has_exactly_two_feasible_assignments() {
  const auto fixture = make_fixture();
  std::size_t feasible_count = 0;
  for (const auto& assignment : fixture.assignments) {
    const auto candidate = evaluate_assignment(fixture.input, assignment);
    feasible_count += candidate.status == SolverCandidateStatus::Feasible ? 1 : 0;
  }

  const auto initial =
      evaluate_assignment(fixture.input, fixture.initial_assignment);
  const auto cycle = evaluate_assignment(fixture.input, fixture.cycle_assignment);

  check(fixture.assignments.size() == 8 && feasible_count == 2,
        "diagnostic fixture enumerates eight assignments and exactly two are feasible");
  check(actual_traffic(initial) == 30'000 && actual_traffic(cycle) == 0 &&
            initial.objective->scenario_routed_traffic_bytes_per_second ==
                std::vector<std::uint64_t>{30'000} &&
            cycle.objective->scenario_routed_traffic_bytes_per_second ==
                std::vector<std::uint64_t>{0},
        "production evaluation derives 30000 initial and zero rotated traffic");
}

void test_single_moves_are_infeasible_and_swaps_are_forbidden() {
  const auto fixture = make_fixture();
  std::size_t infeasible_single_moves = 0;
  for (std::size_t function = 3; function < 6; ++function) {
    auto neighbor = fixture.initial_assignment;
    neighbor[function] = function == 3 ? 1 : function == 4 ? 2 : 0;
    const auto candidate = evaluate_assignment(fixture.input, neighbor);
    infeasible_single_moves +=
        candidate.status == SolverCandidateStatus::Infeasible ? 1 : 0;
  }

  check(infeasible_single_moves == 3,
        "each single move from A1 B2 C3 is infeasible");
  check(fixture.input.problem.functions[3].allowed_nodes ==
             std::vector<std::string>{"ecu-1", "ecu-2"} &&
             fixture.input.problem.functions[4].allowed_nodes ==
                 std::vector<std::string>{"ecu-2", "ecu-3"} &&
             fixture.input.problem.functions[5].allowed_nodes ==
                 std::vector<std::string>{"ecu-3", "ecu-1"},
        "all three pairwise swaps are forbidden by allowed-node domains");
}

void test_local_search_retains_initial_local_minimum() {
  const auto fixture = make_fixture();
  const auto result = scenario_aware_local_search(
      fixture.input, limits(), ScenarioAwareSearchStart{fixture.initial_assignment});

  check(result.status == ScenarioAwareSearchStatus::CandidateFound &&
            result.locally_optimal && result.improving_moves == 0 &&
            result.improving_swaps == 0 &&
            result.assignment_node_indices == fixture.initial_assignment,
        "local search retains the initial assignment as a local minimum");
}

void test_cycle_improved_mapping_is_accepted_by_full_validator() {
  const auto fixture = make_fixture();
  const auto initial = evaluate_assignment(fixture.input, fixture.initial_assignment);
  const auto cycle = evaluate_assignment(fixture.input, fixture.cycle_assignment);

  check(initial.objective.has_value() && cycle.objective.has_value() &&
            cycle.objective->numerator < initial.objective->numerator,
        "rotated cycle assignment improves the diagnostic objective");
  check(cycle.mapping.has_value() &&
            validate_mapping(fixture.input.problem, *cycle.mapping).feasible(),
        "full validator accepts the cycle-improved mapping");
}

void test_bounded_three_function_move_escapes_and_matches_oracle() {
  const auto fixture = make_fixture();
  auto search_limits = limits();
  search_limits.maximum_three_function_move_combinations = 1;
  const auto result = scenario_aware_local_search(
      fixture.input, search_limits,
      ScenarioAwareSearchStart{fixture.initial_assignment});
  const auto oracle = finite_route_mapping_oracle(fixture.input, {8, 8});

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            !result.locally_optimal && result.improving_moves == 0 &&
            result.improving_swaps == 0 &&
            result.improving_three_function_moves == 1 &&
            result.three_function_move_combinations_examined == 1 &&
            result.assignment_node_indices == fixture.cycle_assignment &&
            result.validation->feasible() &&
            result.candidate_evaluations == 8 &&
            result.objective->scenario_routed_traffic_bytes_per_second ==
                std::vector<std::uint64_t>{0},
        "global three-function cap retains the improved rotation without claiming local optimality");
  check(oracle.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
            oracle.search_space_complete &&
            oracle.assignment_combinations_evaluated == 8 &&
            oracle.route_combinations_evaluated == 8 &&
            result.objective->numerator == oracle.objective->numerator &&
            result.objective->denominator == oracle.objective->denominator,
        "three-function result has exact finite-route oracle parity");
}

void test_balanced_starts_share_one_three_function_cap() {
  const auto fixture = make_fixture();
  auto search_limits = limits();
  search_limits.profiling_enabled = true;
  search_limits.maximum_three_function_move_combinations = 1;
  const ScenarioAwareMultiStartConfig config{
      {ScenarioAwareSearchStart{fixture.initial_assignment}},
      ScenarioAwareMultiStartAllocation::Balanced};
  const auto result =
      scenario_aware_multi_start_search(fixture.input, search_limits, config);

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.three_function_move_combinations_examined == 1 &&
            result.profile.has_value() &&
            result.profile->three_function_move_combinations_examined == 1 &&
            result.assignment_node_indices == fixture.cycle_assignment &&
            result.validation.has_value() && result.validation->feasible() &&
            result.start_telemetry.size() == 2 &&
            result.start_telemetry[1].termination ==
                ScenarioAwareSearchStatus::SearchLimitReached &&
            !result.start_telemetry[1].locally_optimal,
        "balanced starts consume one invocation-global three-function cap");
}

void test_three_adaptive_starts_share_one_three_function_cap() {
  const auto fixture = make_fixture();
  auto search_limits = limits();
  search_limits.profiling_enabled = true;
  search_limits.maximum_three_function_move_combinations = 1;
  const ScenarioAwareSearchStart start{fixture.initial_assignment};
  const ScenarioAwareMultiStartConfig config{
      {start, start}, ScenarioAwareMultiStartAllocation::AdaptiveBalanced};
  const auto result =
      scenario_aware_multi_start_search(fixture.input, search_limits, config);

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.starts_attempted == 3 && result.starts_completed == 0 &&
            result.start_telemetry.size() == 3 &&
            result.three_function_move_combinations_examined == 1 &&
            result.profile.has_value() &&
            result.profile->three_function_move_combinations_examined == 1 &&
            result.start_telemetry[0]
                    .three_function_move_combinations_examined == 1 &&
            result.start_telemetry[1]
                    .three_function_move_combinations_examined == 0 &&
            result.start_telemetry[2]
                    .three_function_move_combinations_examined == 0 &&
            result.assignment_node_indices == fixture.cycle_assignment &&
            result.validation.has_value() && result.validation->feasible(),
        "three adaptive starts consume one invocation-global cycle cap");
}

void test_three_function_move_shares_candidate_budget() {
  const auto fixture = make_fixture();
  auto search_limits = limits();
  search_limits.maximum_candidate_evaluations = 4;
  search_limits.maximum_three_function_move_combinations = 1;
  const auto result = scenario_aware_local_search(
      fixture.input, search_limits,
      ScenarioAwareSearchStart{fixture.initial_assignment});

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.candidate_evaluations == 4 &&
            result.assignment_node_indices == fixture.initial_assignment &&
            result.mapping.has_value() && result.validation->feasible() &&
            result.improving_three_function_moves == 0 &&
            !result.locally_optimal,
        "three-function scan shares the route-candidate budget and retains the complete feasible incumbent");
}

}

int main() {
  std::cout << "DIAGNOSTIC FIXTURE: local-search 3-ECU cycle trap; not evidence that current scenarios suffer this trap\n";
  test_diagnostic_fixture_has_exactly_two_feasible_assignments();
  test_single_moves_are_infeasible_and_swaps_are_forbidden();
  test_local_search_retains_initial_local_minimum();
  test_cycle_improved_mapping_is_accepted_by_full_validator();
  test_bounded_three_function_move_escapes_and_matches_oracle();
  test_balanced_starts_share_one_three_function_cap();
  test_three_adaptive_starts_share_one_three_function_cap();
  test_three_function_move_shares_candidate_budget();
  return failures == 0 ? 0 : 1;
}
