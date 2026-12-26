#include "ee/mapping_solver.hpp"
#include "mapping_solver_fixtures.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <sstream>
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

FiniteRouteOracleResult solve(MappingSolverInput input) {
  return finite_route_mapping_oracle(input, {100, 100});
}

void keep_first_scenario(MappingSolverInput& input) {
  input.problem.scenarios.resize(1);
  for (auto& function : input.problem.functions) {
    function.periods.erase(
        std::remove_if(function.periods.begin(), function.periods.end(),
                       [](const auto& period) {
                         return period.scenario_id != "s1";
                       }),
        function.periods.end());
    function.cpu_costs.erase(
        std::remove_if(function.cpu_costs.begin(), function.cpu_costs.end(),
                       [](const auto& cost) {
                         return cost.scenario_id != "s1";
                       }),
        function.cpu_costs.end());
  }
  for (auto& edge : input.problem.edges) edge.rates.resize(1);
  input.objective.scenario_weights = {{"s1", 1}};
}

void test_objectives_and_exact_fractional_rounding() {
  auto nominal = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  auto robust = nominal;
  robust.objective.kind = SolverObjectiveKind::RobustWorst;
  const auto nominal_result = solve(std::move(nominal));
  const auto robust_result = solve(std::move(robust));

  check(nominal_result.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
            nominal_result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*nominal_result.mapping, "X") ==
                "n2" &&
            nominal_result.objective->numerator == 1'862'000'000 &&
            nominal_result.objective->denominator == 300'000'000,
        "nominal weighted mean peak plus traffic chooses n2 exactly");
  check(robust_result.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
            robust_result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*robust_result.mapping, "X") ==
                "n1" &&
            robust_result.objective->numerator == 2'112'000'000 &&
            robust_result.objective->denominator == 300'000'000,
        "robust worst peak plus the same traffic chooses n1 exactly");
  check(robust_result.mapping->routes.front().link_ids ==
            std::vector<std::string>{"n1-n3"} &&
            validate_mapping(
                mapping_solver_test::make_tradeoff_input(
                    SolverObjectiveKind::RobustWorst)
                    .problem,
                *robust_result.mapping)
                .feasible(),
        "finite-route oracle selects the lower-traffic directed route and round-trips validator");
}

void test_hard_constraints_change_or_reject_candidates() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.functions[2].required_interfaces = {"can"};
  input.problem.functions[2].io_zone = "front";
  auto result = solve(input);
  check(result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n1",
        "hardware interface and I/O zone affinity are hard constraints");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.nodes[1].memory_capacity_bytes = 1;
  result = solve(input);
  check(result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n1",
        "scenario-independent RAM capacity is a hard constraint");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.relations = {
      {FunctionRelationKind::ColocateNode, {"A", "X"}}};
  result = solve(input);
  check(result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n1",
        "colocation is a hard constraint");

  input.problem.relations = {
      {FunctionRelationKind::SeparateNode, {"A", "X"}},
      {FunctionRelationKind::SeparateFailureDomain, {"A", "X"}}};
  result = solve(input);
  check(result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n2",
        "node and failure-domain separation are hard constraints");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.nodes[1].cpu_capacity_microcores = 800'000;
  result = solve(input);
  check(result.mapping.has_value() &&
            mapping_solver_test::assigned_node(*result.mapping, "X") == "n1",
        "every scenario CPU capacity is a hard constraint");

  input.problem.links[0].bandwidth_bytes_per_second = 7;
  result = solve(input);
  check(result.mapping.has_value() && result.mapping->routes.front().link_ids ==
                                          std::vector<std::string>({"n1-n2", "n2-n3"}),
        "fractional payload rate is ceiling-rounded before link capacity routing");
}

void test_scope_limits_and_invalid_input_are_explicit() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.route_candidates.front().candidates.clear();
  const auto scoped_infeasible = solve(input);
  check(scoped_infeasible.status ==
            FiniteRouteOracleStatus::NoFeasibleWithinCandidates &&
            scoped_infeasible.search_space_complete,
        "missing endpoint routes proves only finite-candidate infeasibility");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto capped = finite_route_mapping_oracle(input, {1, 1});
  check(capped.status == FiniteRouteOracleStatus::SearchLimitReached &&
            !capped.search_space_complete && capped.mapping.has_value() &&
            capped.objective.has_value(),
        "oracle cap is incomplete search and retains its feasible incumbent");

  input.objective.cpu_scale_ppm = 0;
  check(validate_mapping_solver_input(input).status ==
            MappingSolverInputStatus::InvalidConfiguration,
        "zero objective scale is rejected instead of relaxed");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.problem.nodes[0].cpu_capacity_microcores =
      std::numeric_limits<std::uint64_t>::max();
  check(validate_mapping_solver_input(input).status ==
            MappingSolverInputStatus::UnsupportedNumericRange,
        "double-exact MILP coefficient overflow is reported unsupported");
}

void test_numeric_range_is_independent_of_objective_weights() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  keep_first_scenario(input);
  input.problem.edges.clear();
  input.route_candidates.clear();
  input.objective.scenario_weights.front().weight =
      std::numeric_limits<std::uint64_t>::max();
  input.objective.cpu_weight = 0;
  input.objective.traffic_weight = 1;
  input.objective.cpu_scale_ppm = 1;
  input.objective.traffic_scale_bytes_per_second = 1;
  const auto zero_cpu_validation = validate_mapping_solver_input(input);
  const auto zero_cpu_oracle = solve(input);
  check(zero_cpu_validation.status ==
            MappingSolverInputStatus::UnsupportedNumericRange &&
            zero_cpu_oracle.status ==
                FiniteRouteOracleStatus::UnsupportedNumericRange,
        "zero CPU weight cannot hide weighted peak overflow or become infeasible");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  keep_first_scenario(input);
  input.problem.edges.clear();
  input.route_candidates.clear();
  input.objective.cpu_weight = 1;
  input.objective.traffic_weight = 0;
  input.objective.cpu_scale_ppm =
      std::numeric_limits<std::uint64_t>::max();
  input.objective.traffic_scale_bytes_per_second = 2;
  const auto zero_traffic_validation = validate_mapping_solver_input(input);
  const auto zero_traffic_oracle = solve(input);
  check(zero_traffic_validation.status ==
            MappingSolverInputStatus::UnsupportedNumericRange &&
            zero_traffic_oracle.status ==
                FiniteRouteOracleStatus::UnsupportedNumericRange,
        "zero traffic weight cannot hide objective denominator overflow");

  input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.objective.cpu_weight = 1;
  input.objective.traffic_weight = 0;
  input.problem.edges.front().payload_bytes =
      solver_maximum_exact_integer + 1;
  for (auto& rate : input.problem.edges.front().rates) {
    rate.messages_numerator = 1;
    rate.messages_denominator = 1;
  }
  input.problem.links.front().bandwidth_bytes_per_second =
      solver_maximum_exact_integer;
  check(validate_mapping_solver_input(input).status ==
            MappingSolverInputStatus::UnsupportedNumericRange,
        "hard link traffic above exact double range is unsupported even at zero traffic weight");
}

void test_bridge_contains_full_typed_model_and_candidate_indices() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  std::ostringstream output;
  const auto bridge = write_mapping_solver_json(input, output);
  const auto text = output.str();
  check(bridge.status == MappingSolverInputStatus::Ready &&
            text.find("\"functions\"") != std::string::npos &&
            text.find("\"relations\"") != std::string::npos &&
            text.find("\"route_candidates\"") != std::string::npos &&
            text.find("\"cpu_scale_ppm\":1000000") != std::string::npos,
        "C++ bridge emits model, constraints, finite routes, and objective scales");

  const auto candidate = mapping_from_solver_indices(input, {0, 1, 0, 2}, {0});
  check(candidate.status == SolverCandidateStatus::Feasible &&
            candidate.mapping.has_value() && candidate.objective.has_value() &&
            candidate.validation->feasible(),
        "indexed solver candidate reconstructs and validates through C++ authority");
}

}

int main() {
  test_objectives_and_exact_fractional_rounding();
  test_hard_constraints_change_or_reject_candidates();
  test_scope_limits_and_invalid_input_are_explicit();
  test_numeric_range_is_independent_of_objective_weights();
  test_bridge_contains_full_typed_model_and_candidate_indices();
  return failures == 0 ? 0 : 1;
}
