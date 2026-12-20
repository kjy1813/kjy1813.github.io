#include "ee/mapping_solver.hpp"
#include "mapping_solver_fixtures.hpp"

#include <iostream>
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

ScenarioAwareSearchStart start() { return {{0, 1, 0, 2}}; }

void test_zero_candidate_budget_starts_no_evaluation() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, {0, 100, 60'000'000'000}, start());

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.candidate_evaluations == 0 && !result.mapping.has_value() &&
            result.local_search_iterations == 0,
        "zero candidate budget performs no candidate evaluation");
}

void test_zero_iteration_budget_retains_initialized_candidate() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  const auto result = scenario_aware_local_search(
      input, {1'000, 0, 60'000'000'000}, start());

  check(result.status == ScenarioAwareSearchStatus::SearchLimitReached &&
            result.candidate_evaluations == 2 && result.mapping.has_value() &&
            result.validation->feasible() &&
            result.local_search_iterations == 0 && !result.locally_optimal,
        "zero iteration budget retains only the initialized candidate");
}

}

int main() {
  test_zero_candidate_budget_starts_no_evaluation();
  test_zero_iteration_budget_retains_initialized_candidate();
  return failures == 0 ? 0 : 1;
}
