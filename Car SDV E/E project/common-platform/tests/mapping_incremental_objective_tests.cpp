#include "mapping_solver_fixtures.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_internal.hpp"
#include "mapping_solver_search_internal.hpp"
#include "diagnostic/mapping_cycle_trap_fixture.hpp"

#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace zonalsdv::ee;
using zonalsdv::ee::detail::IncrementalObjectiveState;
int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool equal(const MappingSolverObjectiveValue& left,
           const MappingSolverObjectiveValue& right) {
  return left.numerator == right.numerator &&
         left.denominator == right.denominator &&
         left.scenario_peak_cpu_ppm == right.scenario_peak_cpu_ppm &&
         left.scenario_routed_traffic_bytes_per_second ==
             right.scenario_routed_traffic_bytes_per_second;
}

std::optional<MappingSolverObjectiveValue> full_objective(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes) {
  const auto candidate = mapping_from_solver_indices(input, assignments, routes);
  if (candidate.status != SolverCandidateStatus::Feasible ||
      !candidate.validation->feasible()) {
    return std::nullopt;
  }
  const auto validation = validate_mapping(input.problem, *candidate.mapping);
  if (!validation.feasible()) return std::nullopt;
  return detail::evaluate_solver_objective(input, *candidate.mapping);
}

void check_state(IncrementalObjectiveState& state,
                 const MappingSolverInput& input,
                 const std::vector<std::size_t>& assignments,
                 const std::vector<std::size_t>& routes,
                 const char* description) {
  const auto incremental = state.evaluate(assignments, routes);
  const auto reference = full_objective(input, assignments, routes);
  check(incremental.has_value() && reference.has_value() &&
            equal(*incremental, *reference),
        description);
}

detail::SearchCandidate accepted_candidate(
    const MappingSolverInput& input,
    std::vector<std::size_t> assignments,
    std::vector<std::size_t> routes) {
  auto candidate = mapping_from_solver_indices(input, assignments, routes);
  return {std::move(assignments), std::move(routes), std::move(candidate)};
}

std::vector<std::uint64_t> all_link_loads(
    const IncrementalObjectiveState& state, const MappingSolverInput& input) {
  std::vector<std::uint64_t> loads;
  for (std::size_t scenario = 0; scenario < input.problem.scenarios.size();
       ++scenario) {
    for (std::size_t link = 0; link < input.problem.links.size(); ++link) {
      loads.push_back(state.link_load(scenario, link));
    }
  }
  return loads;
}

MappingSolverInput make_delta_input() {
  MappingProblem problem;
  problem.scenarios = {{"low"}, {"high"}};
  problem.nodes = {{"n0", 1'000'000, 100, {}, {}, "d0"},
                   {"n1", 1'000'000, 100, {}, {}, "d1"},
                   {"n2", 1'000'000, 100, {}, {}, "d2"}};
  const std::vector<FunctionPeriod> periods = {
      {"low", 1'000'000}, {"high", 1'000'000}};
  const std::vector<FunctionCpuCost> costs = {
      {"low", "n0", 200'000},  {"low", "n1", 300'000},
      {"low", "n2", 400'000},  {"high", "n0", 400'000},
      {"high", "n1", 300'000}, {"high", "n2", 200'000}};
  for (const auto* id : {"a", "b", "c"}) {
    problem.functions.push_back(
        {id, 1'000'000, 1, {"n0", "n1", "n2"}, {}, "", periods, costs});
  }
  problem.functions.push_back(
      {"sink", 1'000'000, 1, {"n2"}, {}, "", periods,
       {{"low", "n2", 0}, {"high", "n2", 0}}});
  problem.edges = {
      {"a-sink", "a", "sink", 4, {{"low", 1, 1}, {"high", 2, 1}}},
      {"b-sink", "b", "sink", 3, {{"low", 1, 1}, {"high", 1, 1}}}};
  problem.links = {{"n0-n1", "n0", "n1", 100},
                   {"n1-n2", "n1", "n2", 100},
                   {"n0-n2", "n0", "n2", 100}};
  return {std::move(problem),
          {{"a-sink",
            {{0, 2, {"n0-n1", "n1-n2"}},
             {0, 2, {"n0-n2"}},
             {1, 2, {"n1-n2"}},
             {2, 2, {}}}},
           {"b-sink",
            {{0, 2, {"n0-n1", "n1-n2"}},
             {0, 2, {"n0-n2"}},
             {1, 2, {"n1-n2"}},
             {2, 2, {}}}}},
          {SolverObjectiveKind::NominalWeightedMean,
           {{"low", 1}, {"high", 2}}, 5, 1, 1'000'000, 100}};
}

void test_transactional_moves_routes_and_rollback() {
  const auto input = make_delta_input();
  const std::vector<std::size_t> base_assignments{0, 1, 2, 2};
  const std::vector<std::size_t> base_routes{0, 2};
  const auto accepted = accepted_candidate(input, base_assignments, base_routes);
  auto state = IncrementalObjectiveState::create(input, accepted);
  check(state.has_value(), "incremental state initializes from feasible base");
  const auto initial = state->objective();

  check_state(*state, input, {1, 0, 2, 2}, {2, 1},
              "swap and both incident route deltas match full objective");
  check(equal(state->objective(), initial) &&
            state->assignments() == base_assignments &&
            state->routes() == base_routes,
        "speculative swap and route updates roll back exactly");
  check_state(*state, input, {1, 2, 0, 2}, {2, 3},
              "three-function cycle and same-node empty route match full objective");
  check(state->commit({1, 2, 0, 2}, {2, 3}),
        "three-function cycle commits");
  check_state(*state, input, base_assignments, base_routes,
              "cycle rollback candidate matches original full objective");
  check(state->commit(base_assignments, base_routes) &&
            equal(state->objective(), initial),
        "repeated cycle commit restores exact original rational");
}

void test_four_function_change_and_rollback_match_full_objective() {
  const auto fixture =
      mapping_cycle_trap_fixture::make_four_function_fixture();
  auto accepted = accepted_candidate(
      fixture.input, fixture.initial_assignment, {0, 0, 0, 0});
  auto state = IncrementalObjectiveState::create(fixture.input, accepted);
  check(state.has_value(), "four-change incremental state initializes");
  const auto initial = state->objective();
  check_state(*state, fixture.input, fixture.improved_assignment, {2, 1, 1, 1},
              "four-function speculative change matches full objective");
  check(state->commit(fixture.improved_assignment, {2, 1, 1, 1}),
        "four-function change commits");
  check_state(*state, fixture.input, fixture.initial_assignment, {0, 0, 0, 0},
              "four-function rollback candidate matches full objective");
  check(state->commit(fixture.initial_assignment, {0, 0, 0, 0}) &&
            equal(state->objective(), initial),
        "four-function rollback restores exact original objective");
}

void test_route_alternatives_shared_link_and_same_edge() {
  const auto input = make_delta_input();
  const auto accepted = accepted_candidate(input, {0, 0, 2, 2}, {0, 0});
  auto state = IncrementalObjectiveState::create(input, accepted);
  check(state.has_value() && state->link_load(0, 0) == 7 &&
            state->link_load(0, 1) == 7,
        "shared links accumulate both edge rates");
  check_state(*state, input, {0, 0, 2, 2}, {1, 1},
              "same endpoints with alternate direct routes match full objective");
  check(state->link_load(0, 0) == 7 && state->link_load(0, 1) == 7,
        "alternate route speculation restores shared-link loads");
  check_state(*state, input, {2, 2, 0, 2}, {3, 3},
              "same-node edges remove routed traffic exactly");
}

void test_peak_transfer_ties_and_repeated_commits() {
  const auto input = make_delta_input();
  const auto accepted = accepted_candidate(input, {0, 1, 2, 2}, {1, 2});
  auto state = IncrementalObjectiveState::create(input, accepted);
  check(state.has_value(), "peak state initializes");
  const auto before = state->objective();
  check_state(*state, input, {2, 1, 0, 2}, {3, 2},
              "peak ownership transfer matches full recomputation");
  check(state->commit({2, 1, 0, 2}, {3, 2}), "peak transfer commits");
  check_state(*state, input, {0, 1, 2, 2}, {1, 2},
              "peak tie transfer rollback matches full recomputation");
  check(state->commit({0, 1, 2, 2}, {1, 2}) &&
            equal(state->objective(), before),
        "peak multiset restores exact numerator and denominator");
}

void test_overflow_rejection_does_not_create_state() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.objective.scenario_weights.front().weight =
      std::numeric_limits<std::uint64_t>::max();
  const auto indexed = detail::evaluate_solver_objective_from_indices(
      input, {0, 1, 0, 2}, {0});
  const auto candidate = mapping_from_solver_indices(input, {0, 1, 0, 2}, {0});
  check(!indexed.has_value() &&
            candidate.status == SolverCandidateStatus::UnsupportedNumericRange,
        "overflow is rejected consistently without partial incremental state");
}

void test_failed_refresh_rolls_back_every_observable_state() {
  const auto input = make_delta_input();
  const std::vector<std::size_t> assignments{0, 1, 2, 2};
  const std::vector<std::size_t> routes{0, 2};
  auto accepted = accepted_candidate(input, assignments, routes);
  auto state = IncrementalObjectiveState::create(input, accepted);
  check(state.has_value(), "transaction failure state initializes");
  const auto objective = state->objective();
  const auto loads = all_link_loads(*state, input);

  state->fail_next_refresh_for_test();
  const auto evaluated = state->evaluate({1, 0, 2, 2}, {2, 1});
  check(!evaluated.has_value() && equal(state->objective(), objective) &&
            state->assignments() == assignments && state->routes() == routes &&
            all_link_loads(*state, input) == loads,
        "failed speculative compose restores objective indices and all links");

  state->fail_next_refresh_for_test();
  const auto committed = state->commit({1, 0, 2, 2}, {2, 1});
  check(!committed && equal(state->objective(), objective) &&
            state->assignments() == assignments && state->routes() == routes &&
            all_link_loads(*state, input) == loads,
        "failed commit compose restores objective indices and all links");
  check_state(*state, input, {1, 0, 2, 2}, {2, 1},
              "state remains usable and exact after both failed transactions");
}

void test_initial_state_must_match_supplied_accepted_objective() {
  const auto input = make_delta_input();
  auto accepted = accepted_candidate(input, {0, 1, 2, 2}, {0, 2});
  ++accepted.candidate.objective->numerator;
  const auto state = IncrementalObjectiveState::create(input, accepted);
  check(!state.has_value(),
        "recomposed initial state rejects mismatched accepted objective");
}

void test_initialization_is_accounted_and_deadline_checked_before_neighbors() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  auto incumbent = accepted_candidate(input, {0, 1, 0, 2}, {0});
  ScenarioAwareSearchResult result;
  result.profile.emplace();
  result.profile->validator_calls = 7;
  result.profile->objective_calls = 5;
  ScenarioAwareSearchLimits limits{1'000, 100, 0};
  limits.incremental_objective_enabled = true;
  detail::SearchDeadline deadline(0);
  detail::SearchBudget budget;

  const auto outcome = detail::improve_local_search_start(
      input, {limits, deadline, result, budget, false}, std::move(incumbent));
  check(outcome.status == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            result.wall_time_limit_reached &&
            result.candidate_evaluations == 0 &&
            result.profile->validator_calls == 7 &&
            result.profile->objective_calls == 5 &&
            result.profile->incremental_objective_initializations == 1,
        "state initialization has no hidden candidate work and checks deadline");
}

}

int main() {
  test_transactional_moves_routes_and_rollback();
  test_four_function_change_and_rollback_match_full_objective();
  test_route_alternatives_shared_link_and_same_edge();
  test_peak_transfer_ties_and_repeated_commits();
  test_overflow_rejection_does_not_create_state();
  test_failed_refresh_rolls_back_every_observable_state();
  test_initial_state_must_match_supplied_accepted_objective();
  test_initialization_is_accounted_and_deadline_checked_before_neighbors();
  return failures == 0 ? 0 : 1;
}
