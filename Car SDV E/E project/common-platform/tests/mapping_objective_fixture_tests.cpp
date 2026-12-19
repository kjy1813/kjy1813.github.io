#include "ee/mapping.hpp"
#include "ee/mapping_objective_fixture.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace fixture = zonalsdv::ee::objective_fixture;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

std::string assigned_node(const zonalsdv::ee::FunctionMapping& mapping,
                          const std::string& function_id) {
  const auto assignment = std::find_if(
      mapping.assignments.begin(), mapping.assignments.end(),
      [&](const auto& value) { return value.function_id == function_id; });
  return assignment == mapping.assignments.end() ? "" : assignment->node_id;
}

void test_fixture_has_exact_cpu_only_contract() {
  const auto problem = fixture::make_problem();
  bool complete_costs = true;
  for (const auto& function : problem.functions) {
    complete_costs = complete_costs &&
                     function.cpu_costs.size() ==
                         function.allowed_nodes.size() * problem.scenarios.size();
  }
  check(problem.scenarios.size() == 3 && problem.functions.size() == 3 &&
            problem.nodes.size() == 2 && problem.edges.empty() &&
            problem.links.empty() && complete_costs,
        "fixture has three scenarios, A/B/X, two nodes, complete costs, and zero communication");
  check(problem.nodes[0].cpu_capacity_microcores == 1'000'000 &&
            problem.nodes[1].cpu_capacity_microcores == 1'000'000 &&
            problem.nodes[0].memory_capacity_bytes == 1 &&
            problem.nodes[1].memory_capacity_bytes == 1,
        "fixture uses equal one-core nodes and inactive RAM capacity");
}

void test_explicit_evaluator_reports_both_candidate_vectors() {
  const auto x_ecu1 =
      fixture::evaluate_mapping(fixture::make_mapping("ecu-1"));
  const auto x_ecu2 =
      fixture::evaluate_mapping(fixture::make_mapping("ecu-2"));
  check(x_ecu1.validation.feasible() && x_ecu1.metrics.has_value() &&
            x_ecu1.metrics->scenario_peak_cpu_ppm ==
                std::vector<std::uint64_t>({700'000, 650'000, 600'000}) &&
            x_ecu1.metrics->nominal_peak_sum_ppm == 1'950'000 &&
            x_ecu1.metrics->worst_scenario_peak_ppm == 700'000,
        "X on ECU1 has exact robust vector, nominal sum, and worst peak");
  check(x_ecu2.validation.feasible() && x_ecu2.metrics.has_value() &&
            x_ecu2.metrics->scenario_peak_cpu_ppm ==
                std::vector<std::uint64_t>({500'000, 450'000, 900'000}) &&
            x_ecu2.metrics->nominal_peak_sum_ppm == 1'850'000 &&
            x_ecu2.metrics->worst_scenario_peak_ppm == 900'000,
        "X on ECU2 has exact nominal vector, sum, and worst peak");
}

void test_objective_order_is_explicit_and_lexicographic() {
  const fixture::ObjectiveMetrics low_sum_high_worst{
      {500'000, 450'000, 900'000}, 1'850'000, 900'000};
  const fixture::ObjectiveMetrics high_sum_low_worst{
      {700'000, 650'000, 600'000}, 1'950'000, 700'000};
  check(fixture::objective_less(fixture::ObjectiveKind::NominalMeanPeak,
                                low_sum_high_worst, high_sum_low_worst) &&
            !fixture::objective_less(fixture::ObjectiveKind::NominalMeanPeak,
                                     high_sum_low_worst, low_sum_high_worst),
        "nominal objective orders by exact scenario-peak sum before worst peak");
  check(fixture::objective_less(fixture::ObjectiveKind::RobustWorstPeak,
                                high_sum_low_worst, low_sum_high_worst) &&
            !fixture::objective_less(fixture::ObjectiveKind::RobustWorstPeak,
                                     low_sum_high_worst, high_sum_low_worst),
        "robust objective orders by worst peak before scenario-peak sum");
  check(!fixture::objective_less(fixture::ObjectiveKind::RobustWorstPeak,
                                 high_sum_low_worst, high_sum_low_worst),
        "equal objective metrics retain first canonical enumeration candidate");
}

void test_complete_enumeration_selects_opposite_mappings() {
  const auto nominal = fixture::enumerate(fixture::ObjectiveKind::NominalMeanPeak);
  const auto robust = fixture::enumerate(fixture::ObjectiveKind::RobustWorstPeak);
  check(nominal.status == fixture::EnumerationStatus::Optimal &&
            nominal.assignments_evaluated == 2 &&
            nominal.feasible_assignments == 2 && nominal.mapping.has_value() &&
            assigned_node(*nominal.mapping, "X") == "ecu-2" &&
            nominal.metrics->nominal_peak_sum_ppm == 1'850'000,
        "complete nominal enumeration chooses X on ECU2");
  check(robust.status == fixture::EnumerationStatus::Optimal &&
            robust.assignments_evaluated == 2 &&
            robust.feasible_assignments == 2 && robust.mapping.has_value() &&
            assigned_node(*robust.mapping, "X") == "ecu-1" &&
            robust.metrics->worst_scenario_peak_ppm == 700'000 &&
            robust.metrics->nominal_peak_sum_ppm == 1'950'000,
        "complete robust enumeration chooses X on ECU1");
}

void test_invalid_and_infeasible_candidates_are_not_scored() {
  auto invalid = fixture::make_mapping("ecu-1");
  invalid.assignments.back().node_id = "unknown";
  const auto invalid_result = fixture::evaluate_mapping(invalid);
  auto infeasible = fixture::make_mapping("ecu-1");
  infeasible.assignments.front().node_id = "ecu-2";
  const auto infeasible_result = fixture::evaluate_mapping(infeasible);
  check(invalid_result.validation.status ==
                zonalsdv::ee::MappingValidationStatus::InvalidMapping &&
            !invalid_result.metrics.has_value(),
        "invalid candidate is rejected without objective metrics");
  check(infeasible_result.validation.status ==
                zonalsdv::ee::MappingValidationStatus::InfeasibleMapping &&
            !infeasible_result.metrics.has_value(),
        "infeasible candidate is rejected without objective metrics");
}

void test_existing_lexicographic_cost_api_remains_independent() {
  const auto problem = fixture::make_problem();
  const auto x_ecu1 = zonalsdv::ee::evaluate_mapping_cost(
      problem, fixture::make_mapping("ecu-1"));
  const auto x_ecu2 = zonalsdv::ee::evaluate_mapping_cost(
      problem, fixture::make_mapping("ecu-2"));
  check(zonalsdv::ee::mapping_cost_less(*x_ecu1.cost, *x_ecu2.cost),
        "existing mapping_cost_less still prefers its original worst-CPU order");
}

}

int main() {
  test_fixture_has_exact_cpu_only_contract();
  test_explicit_evaluator_reports_both_candidate_vectors();
  test_objective_order_is_explicit_and_lexicographic();
  test_complete_enumeration_selects_opposite_mappings();
  test_invalid_and_infeasible_candidates_are_not_scored();
  test_existing_lexicographic_cost_api_remains_independent();
  return failures == 0 ? 0 : 1;
}
