#include "ee/mapping_solver.hpp"

#include <iostream>
#include <string>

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

MappingSolverInput make_separation_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n1", 1'000'000, 10, {}, {}, "domain-1"},
                   {"n2", 1'000'000, 10, {}, {}, "domain-2"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"first", 1'000'000, 1, {"n1", "n2"}, {}, "", periods,
       {{"scenario", "n1", 100'000}, {"scenario", "n2", 100'000}}},
      {"second", 1'000'000, 1, {"n1", "n2"}, {}, "", periods,
       {{"scenario", "n1", 100'000}, {"scenario", "n2", 100'000}}}};
  problem.relations = {
      {FunctionRelationKind::SeparateNode, {"first", "second"}}};
  return {std::move(problem), {},
          {SolverObjectiveKind::RobustWorst, {{"scenario", 1}}, 1, 0,
           1'000'000, 1}};
}

MappingSolverInput make_alternate_route_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"source", 1'000'000, 10, {}, {}, "domain-1"},
                   {"sink", 1'000'000, 10, {}, {}, "domain-2"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"producer", 1'000'000, 1, {"source"}, {}, "", periods,
       {{"scenario", "source", 100'000}}},
      {"consumer", 1'000'000, 1, {"sink"}, {}, "", periods,
       {{"scenario", "sink", 100'000}}}};
  problem.edges = {{"data", "producer", "consumer", 10,
                    {{"scenario", 1, 1}}}};
  problem.links = {{"narrow", "source", "sink", 1},
                   {"wide", "source", "sink", 100}};
  return {std::move(problem),
          {{"data", {{0, 1, {"narrow"}}, {0, 1, {"wide"}}}}},
          {SolverObjectiveKind::RobustWorst, {{"scenario", 1}}, 1, 0,
           1'000'000, 1}};
}

MappingSolverInput make_colliding_overload_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"shared", 100'000, 10, {}, {}, "domain-1"},
                   {"alternate-a", 1'000'000, 10, {}, {}, "domain-2"},
                   {"alternate-b", 1'000'000, 10, {}, {}, "domain-3"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"shared", 1'000'000, 1, {"shared", "alternate-a", "alternate-b"},
       {}, "", periods, {{"scenario", "shared", 100'000},
                         {"scenario", "alternate-a", 100'000},
                         {"scenario", "alternate-b", 100'000}}},
      {"peer", 1'000'000, 1, {"shared"}, {}, "", periods,
       {{"scenario", "shared", 100'000}}}};
  return {std::move(problem), {},
          {SolverObjectiveKind::RobustWorst, {{"scenario", 1}}, 1, 0,
           1'000'000, 1}};
}

MappingSolverInput make_multi_edge_no_route_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n1", 1'000'000, 10, {}, {}, "domain-1"},
                   {"n2", 1'000'000, 10, {}, {}, "domain-2"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"first", 1'000'000, 1, {"n1"}, {}, "", periods,
       {{"scenario", "n1", 100'000}}},
      {"second", 1'000'000, 1, {"n2"}, {}, "", periods,
       {{"scenario", "n2", 100'000}}},
      {"third", 1'000'000, 1, {"n1"}, {}, "", periods,
       {{"scenario", "n1", 100'000}}}};
  problem.edges = {{"first-edge", "first", "second", 1, {{"scenario", 1, 1}}},
                   {"second-edge", "second", "third", 1,
                    {{"scenario", 1, 1}}}};
  return {std::move(problem),
          {{"first-edge", {}}, {"second-edge", {}}},
          {SolverObjectiveKind::RobustWorst, {{"scenario", 1}}, 1, 0,
           1'000'000, 1}};
}

void test_conflict_ordering_is_deterministic_and_repairs_seed() {
  const auto input = make_separation_fixture();
  const ScenarioAwareSearchStart seed{{0, 0}};
  const auto first = cfgr_conflict_guided_reallocation(input, seed, {4, 4});
  const auto second = cfgr_conflict_guided_reallocation(input, seed, {4, 4});

  check(first.status == CfgrSearchStatus::CandidateFound &&
            first.candidate.has_value() && first.candidate->validation->feasible(),
        "CFGR repairs the infeasible seed through full validation");
  check(first.function_order == second.function_order &&
            first.node_orders == second.node_orders &&
            first.route_candidate_evaluations == second.route_candidate_evaluations,
        "CFGR ordering and work counters are deterministic");
  check(first.function_order == std::vector<std::size_t>({1, 0}) &&
            first.neighbors_examined <= 4 && first.route_candidate_evaluations <= 4,
        "separation violation guides the bounded first repair without exceeding caps");
}

void test_zero_route_budget_is_explicit_and_preserves_baselines() {
  const auto input = make_separation_fixture();
  const ScenarioAwareSearchStart seed{{0, 0}};
  const auto zero = cfgr_conflict_guided_reallocation(input, seed, {4, 0});
  auto limits = ScenarioAwareSearchLimits{100, 20, 60'000'000'000};
  const auto local = scenario_aware_local_search(input, limits);
  limits.incremental_objective_enabled = true;
  limits.maximum_four_function_move_combinations = 4;
  const auto four_incremental = scenario_aware_local_search(input, limits);

  check(zero.status == CfgrSearchStatus::SearchLimitReached &&
            zero.route_candidate_evaluations == 0,
        "zero CFGR route budget reports a bounded search limit");
  check(local.status == ScenarioAwareSearchStatus::CandidateFound &&
            four_incremental.status == ScenarioAwareSearchStatus::CandidateFound &&
            local.validation->feasible() && four_incremental.validation->feasible(),
        "Local and four_incremental baselines remain feasible on the same fixture");
}

void test_seed_evaluates_all_routes_and_counts_seed_budget() {
  const auto input = make_alternate_route_fixture();
  const ScenarioAwareSearchStart seed{{0, 1}};
  const auto repaired = cfgr_conflict_guided_reallocation(input, seed, {1, 2});
  const auto zero = cfgr_conflict_guided_reallocation(input, seed, {1, 0});

  check(repaired.status == CfgrSearchStatus::CandidateFound &&
            repaired.candidate.has_value() &&
            repaired.candidate->validation->feasible() &&
            repaired.route_candidate_evaluations == 2,
        "CFGR evaluates alternate seed routes and retains the feasible route");
  check(zero.status == CfgrSearchStatus::SearchLimitReached &&
            zero.route_candidate_evaluations == 0 && !zero.candidate.has_value(),
        "zero route budget prevents seed evaluation and reports a limit");
}

void test_issue_kind_disambiguates_colliding_ids_and_avoids_overloaded_node() {
  const auto input = make_colliding_overload_fixture();
  const auto result = cfgr_conflict_guided_reallocation(
      input, {{0, 0}}, {4, 4});

  check(result.node_orders.size() > 0 && result.node_orders[0].size() == 3 &&
            result.node_orders[0].front() == 1 &&
            result.node_orders[0][1] == 2 && result.node_orders[0].back() == 0,
        "node capacity feedback ranks non-overloaded alternatives before the overloaded node");
  check(result.function_order == std::vector<std::size_t>({0, 1}),
        "node capacity feedback does not become function feedback when IDs collide");
}

void test_multi_edge_no_route_counts_assignment_once() {
  const auto result = cfgr_conflict_guided_reallocation(
      make_multi_edge_no_route_fixture(), {{0, 1, 0}}, {4, 4});

  check(result.status == CfgrSearchStatus::NoRouteCandidate &&
            result.assignments_without_route_candidates == 1,
        "multiple empty edge choices count one route-less assignment");
}

}

int main() {
  test_conflict_ordering_is_deterministic_and_repairs_seed();
  test_zero_route_budget_is_explicit_and_preserves_baselines();
  test_seed_evaluates_all_routes_and_counts_seed_budget();
  test_issue_kind_disambiguates_colliding_ids_and_avoids_overloaded_node();
  test_multi_edge_no_route_counts_assignment_once();
  return failures == 0 ? 0 : 1;
}
