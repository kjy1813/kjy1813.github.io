#include "ee/mapping_solver.hpp"
#include "mapping_solver_fixtures.hpp"

#include <iostream>
#include <optional>
#include <string>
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

MappingSolverInput make_swap_input(const bool separate_nodes) {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n1", 1'000'000, 10, {}, {}, "domain-1"},
                   {"n2", 1'000'000, 10, {}, {}, "domain-2"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"left", 1'000'000, 1, {"n1", "n2"}, {}, "", periods,
       {{"scenario", "n1", 900'000}, {"scenario", "n2", 100'000}}},
      {"right", 1'000'000, 1, {"n1", "n2"}, {}, "", periods,
       {{"scenario", "n1", 100'000}, {"scenario", "n2", 900'000}}}};
  if (separate_nodes) {
    problem.relations = {
        {FunctionRelationKind::SeparateNode, {"left", "right"}}};
  }
  return {std::move(problem), {},
          {SolverObjectiveKind::RobustWorst,
           {{"scenario", 1}},
           1,
           0,
           1'000'000,
           1}};
}

MappingSolverInput make_coordinated_separation_input() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n1", 1'000'000, 10, {}, {}, "domain-1"},
                   {"n2", 1'000'000, 10, {}, {}, "domain-2"},
                   {"n3", 1'000'000, 10, {}, {}, "domain-3"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  for (const auto* function_id : {"first", "second", "third"}) {
    problem.functions.push_back(
        {function_id,
         1'000'000,
         1,
         {"n1", "n2", "n3"},
         {},
         "",
         periods,
         {{"scenario", "n1", 100'000},
          {"scenario", "n2", 100'000},
          {"scenario", "n3", 100'000}}});
  }
  problem.relations = {{FunctionRelationKind::SeparateNode,
                        {"first", "second", "third"}}};
  return {std::move(problem), {},
          {SolverObjectiveKind::RobustWorst,
           {{"scenario", 1}},
           1,
           0,
           1'000'000,
           1}};
}

ScenarioAwareSearchLimits generous_limits() {
  return {1'000, 100, 60'000'000'000};
}

ScenarioAwareSearchStart start(std::vector<std::size_t> assignments) {
  return {std::move(assignments)};
}

void test_improving_move_and_objective_parity() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, generous_limits(), start({0, 1, 0, 2}));
  const auto reconstructed = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);

  check(result.status == ScenarioAwareSearchStatus::CandidateFound &&
            result.improving_moves == 1 && result.improving_swaps == 0 &&
            result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n2",
        "best-improvement applies the improving single-function move");
  check(result.objective.has_value() && reconstructed.objective.has_value() &&
            result.objective->numerator == reconstructed.objective->numerator &&
            result.objective->denominator ==
                reconstructed.objective->denominator &&
            reconstructed.validation->feasible(),
        "local-search objective and mapping match authoritative reconstruction");
}

void test_improving_swap_and_invalid_neighbors() {
  const auto input = make_swap_input(true);
  const auto result = scenario_aware_local_search(
      input, generous_limits(), start({0, 1}));

  check(result.status == ScenarioAwareSearchStatus::CandidateFound &&
            result.improving_moves == 0 && result.improving_swaps == 1 &&
            result.assignment_node_indices == std::vector<std::size_t>({1, 0}) &&
            result.objective->scenario_peak_cpu_ppm ==
                std::vector<std::uint64_t>({100'000}),
        "best-improvement applies a swap that beats all moves");
  check(result.infeasible_candidates >= 2 && result.locally_optimal,
        "infeasible move neighbors are rejected without stopping the search");
}

void test_unchanged_local_optimum_is_deterministic() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::RobustWorst);
  const auto first = scenario_aware_local_search(
      input, generous_limits(), start({0, 1, 0, 2}));
  const auto second = scenario_aware_local_search(
      input, generous_limits(), start({0, 1, 0, 2}));

  check(first.status == ScenarioAwareSearchStatus::CandidateFound &&
            first.locally_optimal && first.improving_moves == 0 &&
            first.improving_swaps == 0 &&
            first.assignment_node_indices == second.assignment_node_indices &&
            first.route_candidate_indices == second.route_candidate_indices &&
            first.objective->numerator == second.objective->numerator &&
            first.candidate_evaluations == second.candidate_evaluations,
        "an unchanged local optimum is repeatably identical");
}

void test_no_route_and_infeasible_candidate_are_distinct() {
  auto no_route = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  no_route.route_candidates.front().candidates.clear();
  const auto missing = scenario_aware_local_search(
      no_route, generous_limits(), start({0, 1, 0, 2}));

  auto infeasible = make_swap_input(false);
  infeasible.problem.nodes[0].cpu_capacity_microcores = 50'000;
  infeasible.problem.nodes[1].cpu_capacity_microcores = 50'000;
  const auto rejected = scenario_aware_local_search(
      infeasible, generous_limits(), start({0, 1}));

  check(missing.status ==
            ScenarioAwareSearchStatus::HeuristicNoRouteCandidate &&
            missing.candidate_evaluations == 0 &&
            missing.assignments_without_route_candidates == 1,
        "missing finite endpoint routes are a no-candidate result");
  check(rejected.status ==
            ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate &&
            rejected.infeasible_candidates == 1,
        "validator-rejected mappings are an infeasible-candidate result");
}

void test_out_of_range_explicit_start_is_invalid_input() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, generous_limits(), start({0, 1, 99, 2}));

  check(result.status == ScenarioAwareSearchStatus::InvalidInput &&
            result.candidate_evaluations == 0 &&
            result.assignments_without_route_candidates == 0 &&
            !result.mapping.has_value(),
        "out-of-range explicit start fails as invalid input before routing");
}

void test_budget_retains_incumbent_without_partial_best_improvement() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, {1, 100, 60'000'000'000}, start({0, 1, 0, 2}));

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.mapping.has_value() && result.candidate_evaluations == 1 &&
            result.assignment_node_indices ==
                std::vector<std::size_t>({0, 1, 0, 2}) &&
            !result.locally_optimal && result.improving_moves == 0,
        "candidate budget truncation retains the prior incumbent");
}

void test_constructive_matches_small_oracle() {
  const auto nominal_input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto robust_input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::RobustWorst);
  const auto nominal =
      scenario_aware_local_search(nominal_input, generous_limits());
  const auto robust =
      scenario_aware_local_search(robust_input, generous_limits());
  const auto nominal_oracle =
      finite_route_mapping_oracle(nominal_input, {100, 100});
  const auto robust_oracle =
      finite_route_mapping_oracle(robust_input, {100, 100});

  check(nominal.status == ScenarioAwareSearchStatus::CandidateFound &&
            robust.status == ScenarioAwareSearchStatus::CandidateFound &&
            nominal.locally_optimal && robust.locally_optimal &&
            nominal_oracle.status ==
                FiniteRouteOracleStatus::OptimalWithinCandidates &&
            robust_oracle.status ==
                FiniteRouteOracleStatus::OptimalWithinCandidates &&
            nominal.objective->numerator ==
                nominal_oracle.objective->numerator &&
            robust.objective->numerator == robust_oracle.objective->numerator &&
            mapping_solver_test::assigned_node(*nominal.mapping, "X") == "n2" &&
            mapping_solver_test::assigned_node(*robust.mapping, "X") == "n1",
        "nominal and robust constructive searches match their tiny oracles");
}

void test_constructive_repairs_coordinated_separation() {
  const auto input = make_coordinated_separation_input();
  const auto result = scenario_aware_local_search(input, generous_limits());
  const auto oracle = finite_route_mapping_oracle(input, {100, 100});

  check(result.status == ScenarioAwareSearchStatus::CandidateFound &&
            result.mapping.has_value() && result.validation->feasible() &&
            oracle.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
            result.objective->numerator == oracle.objective->numerator,
        "constructive repair coordinates three separated function placements");
}

void test_wall_time_bound_retains_completed_incumbent() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, {1'000, 100, 0}, start({0, 1, 0, 2}));

  check(result.status == ScenarioAwareSearchStatus::WallTimeLimitReached &&
            result.wall_time_limit_reached && result.mapping.has_value() &&
            result.validation->feasible() && result.candidate_evaluations == 1 &&
            result.assignment_node_indices ==
                std::vector<std::size_t>({0, 1, 0, 2}),
        "monotonic wall-time bound retains the completed validated incumbent");
}

void test_profiling_is_opt_in_and_accounts_for_search_work() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto unprofiled = scenario_aware_local_search(
      input, generous_limits(), start({0, 1, 0, 2}));
  auto limits = generous_limits();
  limits.profiling_enabled = true;
  const auto profiled = scenario_aware_local_search(
      input, limits, start({0, 1, 0, 2}));

  check(!unprofiled.profile.has_value(),
        "local-search profiling is absent unless explicitly enabled");
  check(profiled.profile.has_value() &&
            profiled.profile->initial_objective_numerator >
                profiled.objective->numerator &&
            profiled.profile->objective_improvement_numerator ==
                profiled.profile->initial_objective_numerator -
                    profiled.objective->numerator,
        "profile records initial quality and exact objective improvement");
  check(profiled.profile->initialization_candidate_evaluations +
                profiled.profile->move_candidate_evaluations +
                profiled.profile->swap_candidate_evaluations +
                profiled.profile
                    ->three_function_move_candidate_evaluations ==
            profiled.candidate_evaluations &&
            profiled.profile->validator_calls ==
                profiled.candidate_evaluations &&
            profiled.profile->objective_calls +
                    profiled.infeasible_candidates ==
                profiled.candidate_evaluations,
        "profile phase and feasible-evaluation counts reconcile exactly");
  check(profiled.profile->move_assignments_considered > 0 &&
            profiled.profile->move_neighbors_examined >=
                profiled.profile->move_assignments_considered &&
            profiled.profile->swap_pairs_examined > 0 &&
            profiled.profile->candidate_evaluation_elapsed_ns >=
                profiled.profile->validator_elapsed_ns +
                    profiled.profile->objective_elapsed_ns,
        "profile separates neighborhood work and nested evaluation timings");
  check(profiled.status == unprofiled.status &&
            profiled.assignment_node_indices ==
                unprofiled.assignment_node_indices &&
            profiled.route_candidate_indices ==
                unprofiled.route_candidate_indices &&
            profiled.objective->numerator == unprofiled.objective->numerator &&
            profiled.objective->denominator ==
                unprofiled.objective->denominator &&
            profiled.candidate_evaluations ==
                unprofiled.candidate_evaluations &&
            profiled.local_search_iterations ==
                unprofiled.local_search_iterations &&
            profiled.improving_moves == unprofiled.improving_moves &&
            profiled.improving_swaps == unprofiled.improving_swaps,
        "profiling preserves the search result and all policy counters");
  check(profiled.profile->start_profiles.size() == 1 &&
            profiled.profile->initialization_elapsed_ns <=
                profiled.profile->start_profiles[0].elapsed_ns &&
            profiled.profile->improvement_elapsed_ns <=
                profiled.profile->start_profiles[0].elapsed_ns &&
            profiled.profile->move_elapsed_ns <=
                profiled.profile->improvement_elapsed_ns &&
            profiled.profile->swap_elapsed_ns <=
                profiled.profile->improvement_elapsed_ns &&
            profiled.profile->three_function_move_elapsed_ns <=
                profiled.profile->improvement_elapsed_ns,
        "inclusive phase timings are nested without exact timestamp assertions");
  check(profiled.profile->three_function_move_elapsed_ns == 0 &&
            profiled.profile->four_function_move_elapsed_ns == 0 &&
            profiled.profile->three_function_move_combinations_examined == 0 &&
            profiled.profile->four_function_move_combinations_examined == 0,
        "disabled exact neighborhoods perform no timed or counted work");
}

void test_profile_accounts_early_stopped_initialization() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, {1, 100, 60'000'000'000, true}, start({0, 1, 0, 2}));

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.candidate_evaluations == 1 && result.profile.has_value() &&
            result.profile->initialization_candidate_evaluations == 1 &&
            result.profile->move_candidate_evaluations == 0 &&
            result.profile->start_profiles.size() == 1 &&
            result.profile->start_profiles[0]
                    .initialization_candidate_evaluations == 1 &&
            result.profile->start_profiles[0].candidate_evaluations == 1 &&
            !result.profile->start_profiles[0].initialization_completed,
        "profile attributes an early-stopped initialization evaluation exactly");
}

void test_incremental_objective_is_opt_in_and_exact() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  auto reference_limits = generous_limits();
  reference_limits.profiling_enabled = true;
  auto incremental_limits = reference_limits;
  incremental_limits.incremental_objective_enabled = true;
  const auto reference = scenario_aware_local_search(
      input, reference_limits, start({0, 1, 0, 2}));
  const auto incremental = scenario_aware_local_search(
      input, incremental_limits, start({0, 1, 0, 2}));
  const auto reconstructed = mapping_from_solver_indices(
      input, incremental.assignment_node_indices,
      incremental.route_candidate_indices);

  check(!generous_limits().incremental_objective_enabled,
        "incremental objective is disabled by default");
  check(reference.status == ScenarioAwareSearchStatus::CandidateFound &&
            incremental.status == reference.status &&
            incremental.assignment_node_indices ==
                reference.assignment_node_indices &&
            incremental.route_candidate_indices ==
                reference.route_candidate_indices &&
            incremental.objective.has_value() &&
            reconstructed.objective.has_value() &&
            incremental.objective->numerator ==
                reconstructed.objective->numerator &&
            incremental.objective->denominator ==
                reconstructed.objective->denominator &&
            incremental.objective->scenario_peak_cpu_ppm ==
                reconstructed.objective->scenario_peak_cpu_ppm &&
            incremental.objective
                    ->scenario_routed_traffic_bytes_per_second ==
                reconstructed.objective
                    ->scenario_routed_traffic_bytes_per_second,
        "opt-in incremental neighborhood produces exact reference result");
  check(incremental.profile->validator_calls ==
                incremental.candidate_evaluations &&
            incremental.profile->incremental_objective_initializations == 1 &&
            incremental.profile
                    ->incremental_objective_initialization_elapsed_ns > 0 &&
            reconstructed.validation->feasible(),
        "opt-in path retains Validator authority and accounts state setup");
}

}

int main() {
  test_improving_move_and_objective_parity();
  test_improving_swap_and_invalid_neighbors();
  test_unchanged_local_optimum_is_deterministic();
  test_no_route_and_infeasible_candidate_are_distinct();
  test_out_of_range_explicit_start_is_invalid_input();
  test_budget_retains_incumbent_without_partial_best_improvement();
  test_constructive_matches_small_oracle();
  test_constructive_repairs_coordinated_separation();
  test_wall_time_bound_retains_completed_incumbent();
  test_profiling_is_opt_in_and_accounts_for_search_work();
  test_profile_accounts_early_stopped_initialization();
  test_incremental_objective_is_opt_in_and_exact();
  return failures == 0 ? 0 : 1;
}
