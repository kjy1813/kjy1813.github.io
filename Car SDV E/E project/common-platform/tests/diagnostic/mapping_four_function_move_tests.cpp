#include "ee/mapping_solver.hpp"
#include "mapping_cycle_trap_fixture.hpp"
#include "mapping_solver_search_internal.hpp"

#include <iostream>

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

void test_four_function_neighborhood_escapes_exact_radius_four_trap() {
  const auto fixture = make_four_function_fixture();
  std::size_t feasible_count = 0;
  for (const auto& assignment : fixture.assignments) {
    feasible_count += evaluate_assignment(fixture.input, assignment).status ==
                              SolverCandidateStatus::Feasible
                          ? 1
                          : 0;
  }
  auto old_limits = limits();
  old_limits.maximum_three_function_move_combinations = 7;
  const auto old_result = scenario_aware_local_search(
      fixture.input, old_limits,
      ScenarioAwareSearchStart{fixture.initial_assignment});
  auto four_limits = limits();
  four_limits.profiling_enabled = true;
  four_limits.maximum_three_function_move_combinations = 14;
  four_limits.maximum_four_function_move_combinations = 2;
  const auto four_result = scenario_aware_local_search(
      fixture.input, four_limits,
      ScenarioAwareSearchStart{fixture.initial_assignment});
  const auto oracle = finite_route_mapping_oracle(fixture.input, {24, 24});
  std::cout << "FOUR-FUNCTION COUNTS: old_candidates="
            << old_result.candidate_evaluations
            << " four_candidates=" << four_result.candidate_evaluations
            << " four_combinations="
            << four_result.four_function_move_combinations_examined
            << " oracle_assignments="
            << oracle.assignment_combinations_evaluated << '\n';

  check(fixture.assignments.size() == 24 && feasible_count == 2 &&
            old_result.status == ScenarioAwareSearchStatus::CandidateFound &&
            old_result.locally_optimal &&
            old_result.assignment_node_indices == fixture.initial_assignment &&
            old_result.candidate_evaluations == 13 &&
            old_result.improving_moves == 0 &&
            old_result.improving_swaps == 0 &&
            old_result.improving_three_function_moves == 0,
        "move swap and exact-three neighborhoods remain trapped");
  check(four_result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            !four_result.locally_optimal &&
            four_result.four_function_move_combinations_examined == 2 &&
            four_result.candidate_evaluations == 27 &&
            four_result.improving_four_function_moves == 1 &&
            four_result.assignment_node_indices == fixture.improved_assignment &&
            four_result.validation.has_value() &&
            four_result.validation->feasible() &&
            four_result.profile.has_value() &&
            four_result.profile->four_function_move_combinations_examined == 2 &&
            four_result.profile->four_function_move_candidate_evaluations == 2,
        "bounded exact-four enumerates independent node choices and retains the validated improvement");
  check(oracle.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
            oracle.search_space_complete &&
            oracle.assignment_combinations_evaluated == 24 &&
            oracle.route_combinations_evaluated == 24 &&
            four_result.objective->numerator == oracle.objective->numerator &&
            four_result.objective->denominator == oracle.objective->denominator &&
            four_result.objective->numerator < old_result.objective->numerator,
        "bounded exact-four result is the strict validated finite-route optimum");
}

void test_four_function_cap_is_invocation_global_across_starts() {
  const auto fixture = make_four_function_fixture();
  auto search_limits = limits();
  search_limits.profiling_enabled = true;
  search_limits.maximum_four_function_move_combinations = 2;
  const ScenarioAwareMultiStartConfig config{
      {ScenarioAwareSearchStart{fixture.initial_assignment}},
      ScenarioAwareMultiStartAllocation::Balanced};
  const auto result =
      scenario_aware_multi_start_search(fixture.input, search_limits, config);

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.four_function_move_combinations_examined == 2 &&
            result.profile.has_value() &&
            result.profile->four_function_move_combinations_examined == 2 &&
            result.start_telemetry.size() == 2 &&
            result.start_telemetry[0]
                        .four_function_move_combinations_examined +
                    result.start_telemetry[1]
                        .four_function_move_combinations_examined ==
                2 &&
            result.assignment_node_indices == fixture.improved_assignment &&
            result.validation.has_value() && result.validation->feasible(),
        "balanced starts consume one invocation-global four-function cap");
}

void test_four_function_move_shares_candidate_budget() {
  const auto fixture = make_four_function_fixture();
  auto search_limits = limits();
  search_limits.profiling_enabled = true;
  search_limits.maximum_candidate_evaluations = 7;
  search_limits.maximum_four_function_move_combinations = 2;
  const auto result = scenario_aware_local_search(
      fixture.input, search_limits,
      ScenarioAwareSearchStart{fixture.initial_assignment});

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.candidate_evaluations == 7 &&
            result.four_function_move_combinations_examined == 2 &&
            result.profile->four_function_move_candidate_evaluations == 1 &&
            result.assignment_node_indices == fixture.initial_assignment &&
            result.mapping.has_value() && result.validation->feasible() &&
            result.improving_four_function_moves == 0 &&
            !result.locally_optimal,
        "four-function scan shares the candidate budget and retains the complete incumbent");
}

detail::ExactReassignmentOutcome scan_with_expired_deadline(
    const MappingSolverInput& input,
    const detail::SearchCandidate& incumbent,
    ScenarioAwareSearchResult& result) {
  detail::SearchDeadline deadline(0);
  std::uint64_t budget_combinations = 0;
  return detail::scan_exact_reassignments(
      {input, incumbent.assignments, incumbent, limits(), deadline, result,
       nullptr, 4, 100,
       {budget_combinations, result.four_function_move_combinations_examined,
        nullptr, nullptr}});
}

void test_four_function_scan_observes_deadline_without_viable_tuple() {
  const auto fixture = make_four_function_fixture();
  const detail::SearchCandidate incumbent{
      fixture.initial_assignment, {},
      evaluate_assignment(fixture.input, fixture.initial_assignment)};
  auto no_alternatives = fixture.input;
  for (std::size_t function = 0;
       function < no_alternatives.problem.functions.size(); ++function) {
    no_alternatives.problem.functions[function].allowed_nodes = {
        no_alternatives.problem.nodes[fixture.initial_assignment[function]].id};
  }
  ScenarioAwareSearchResult no_alternative_result;
  const auto no_alternative = scan_with_expired_deadline(
      no_alternatives, incumbent, no_alternative_result);

  auto no_routes = fixture.input;
  no_routes.route_candidates.front().candidates.clear();
  ScenarioAwareSearchResult no_route_result;
  const auto no_route =
      scan_with_expired_deadline(no_routes, incumbent, no_route_result);

  check(no_alternative.stopped ==
                ScenarioAwareSearchStatus::WallTimeLimitReached &&
            no_alternative_result.wall_time_limit_reached &&
            no_alternative_result.four_function_move_combinations_examined ==
                0 &&
            !no_alternative.best.has_value(),
        "exact-four observes an expired deadline while traversing no-choice sets");
  check(no_route.stopped == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            no_route_result.wall_time_limit_reached &&
            no_route_result.four_function_move_combinations_examined == 0 &&
            no_route_result.assignments_without_route_candidates == 0 &&
            !no_route.best.has_value(),
        "exact-four observes an expired deadline before a route-less tuple");
}

}

int main() {
  test_four_function_neighborhood_escapes_exact_radius_four_trap();
  test_four_function_cap_is_invocation_global_across_starts();
  test_four_function_move_shares_candidate_budget();
  test_four_function_scan_observes_deadline_without_viable_tuple();
  return failures == 0 ? 0 : 1;
}
