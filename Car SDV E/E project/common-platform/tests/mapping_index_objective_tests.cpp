#include "ee/mapping_solver.hpp"
#include "mapping_cycle_trap_fixture.hpp"
#include "mapping_solver_fixtures.hpp"
#include "mapping_solver_internal.hpp"

#include <iostream>
#include <limits>
#include <optional>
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

bool equal(const MappingSolverObjectiveValue& left,
           const MappingSolverObjectiveValue& right) {
  return left.numerator == right.numerator &&
         left.denominator == right.denominator &&
         left.scenario_peak_cpu_ppm == right.scenario_peak_cpu_ppm &&
         left.scenario_routed_traffic_bytes_per_second ==
             right.scenario_routed_traffic_bytes_per_second;
}

void check_oracle_parity(const MappingSolverInput& input,
                         const std::vector<std::size_t>& assignments,
                         const std::vector<std::size_t>& routes,
                         const char* description) {
  const auto candidate = mapping_from_solver_indices(input, assignments, routes);
  const auto indexed = detail::evaluate_solver_objective_from_indices(
      input, assignments, routes);
  const auto reference = candidate.mapping.has_value()
                             ? detail::evaluate_solver_objective(input,
                                                                 *candidate.mapping)
                             : std::nullopt;
  check(candidate.status == SolverCandidateStatus::Feasible &&
            candidate.validation->feasible() && indexed.has_value() &&
            reference.has_value() && equal(*indexed, *reference),
        description);
}

void test_repeated_moves_and_route_changes_match_full_recompute() {
  const auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  check_oracle_parity(input, {0, 1, 0, 2}, {0},
                      "initial direct route matches full recomputation");
  check_oracle_parity(input, {0, 1, 1, 2}, {2},
                      "placement move and endpoint route change match full recomputation");
  check_oracle_parity(input, {0, 1, 0, 2}, {1},
                      "move rollback and alternate multi-link path match full recomputation");
  check_oracle_parity(input, {0, 1, 1, 2}, {2},
                      "repeated move after rollback remains exact");
}

void test_nominal_and_robust_vectors_and_fraction_match() {
  auto nominal = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  auto robust = nominal;
  robust.objective.kind = SolverObjectiveKind::RobustWorst;

  check_oracle_parity(nominal, {0, 1, 0, 2}, {1},
                      "nominal vectors and rational match full recomputation");
  check_oracle_parity(robust, {0, 1, 0, 2}, {1},
                      "robust vectors and rational match full recomputation");
}

void test_objective_overflow_matches_full_recompute() {
  auto input = mapping_solver_test::make_tradeoff_input(
      SolverObjectiveKind::NominalWeightedMean);
  input.objective.scenario_weights.front().weight =
      std::numeric_limits<std::uint64_t>::max();
  const auto candidate = mapping_from_solver_indices(input, {0, 1, 0, 2}, {0});
  FunctionMapping mapping{{{"A", "n1"}, {"B", "n2"}, {"X", "n1"},
                           {"T", "n3"}},
                          {{"data", {"n1-n3"}}}};
  const auto indexed = detail::evaluate_solver_objective_from_indices(
      input, {0, 1, 0, 2}, {0});
  const auto reference = detail::evaluate_solver_objective(input, mapping);

  check(candidate.status == SolverCandidateStatus::UnsupportedNumericRange &&
            !indexed.has_value() && !reference.has_value(),
        "objective overflow is rejected identically by indexed and full recomputation paths");
}

void test_cycle_sequence_and_rejections_preserve_validator_authority() {
  const auto fixture = mapping_cycle_trap_fixture::make_fixture();
  std::size_t feasible = 0;
  std::size_t rejected = 0;
  for (const auto& assignments : fixture.assignments) {
    const auto candidate =
        mapping_cycle_trap_fixture::evaluate_assignment(fixture.input,
                                                        assignments);
    if (candidate.status == SolverCandidateStatus::Infeasible) {
      ++rejected;
      check(!candidate.objective.has_value(),
            "validator-rejected cycle neighbor has no objective");
      continue;
    }
    const auto reference =
        detail::evaluate_solver_objective(fixture.input, *candidate.mapping);
    ++feasible;
    check(candidate.status == SolverCandidateStatus::Feasible &&
              candidate.validation->feasible() && reference.has_value() &&
              equal(*candidate.objective, *reference),
          "feasible cycle state matches full objective recomputation");
  }
  check(feasible == 2 && rejected == 6,
        "cycle sequence keeps all six rejected neighbors rejected");
}

}

int main() {
  test_repeated_moves_and_route_changes_match_full_recompute();
  test_nominal_and_robust_vectors_and_fraction_match();
  test_objective_overflow_matches_full_recompute();
  test_cycle_sequence_and_rejections_preserve_validator_authority();
  return failures == 0 ? 0 : 1;
}
