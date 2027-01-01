#include "mapping_solver_bridge_greedy.hpp"

#include <iostream>
#include <vector>

namespace {

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::solver_bridge;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_supported_tiny_mapping_round_trips_exact_objective() {
  const auto input = solver_fixture::make_input(
      "tradeoff", SolverObjectiveKind::RobustWorst);

  const auto result = run_greedy_bridge(input, 1'000);

  check(result.greedy_status == MappingCandidateStatus::CandidateFound &&
            result.projection_status == GreedyProjectionStatus::Exact &&
            result.assignment_node_indices ==
                std::vector<std::size_t>({0, 1, 0, 2}) &&
            result.route_candidate_indices == std::vector<std::size_t>({0}) &&
            result.candidate.has_value() &&
            result.candidate->status == SolverCandidateStatus::Feasible &&
            result.candidate->validation->feasible() &&
            result.candidate->objective->numerator == 2'112'000'000 &&
            result.candidate->objective->denominator == 300'000'000,
        "Greedy tiny mapping round-trips exact robust solver objective");
}

solver_fixture::DiversifiedFixtureConfig diversified_config() {
  return {4,
          3,
          2,
          2,
          1,
          0,
          0,
          0,
          1'000'000,
          256,
          1'000'000,
          solver_fixture::SizeControlledPartition::Train,
          101,
          SolverObjectiveKind::NominalWeightedMean,
          {1, 10, 1, 1'000'000, 1'000'000}};
}

void test_diversified_direct_routes_round_trip_exactly() {
  const auto input =
      solver_fixture::make_diversified_input(diversified_config());

  const auto result = run_greedy_bridge(input, 10'000);
  const auto exact = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);

  check(result.greedy_status == MappingCandidateStatus::CandidateFound &&
            result.projection_status == GreedyProjectionStatus::Exact &&
            result.candidate.has_value() &&
            result.candidate->status == SolverCandidateStatus::Feasible &&
            result.candidate->validation->feasible() && exact.objective.has_value() &&
            result.candidate->objective->numerator == exact.objective->numerator &&
            result.candidate->objective->denominator ==
                exact.objective->denominator,
        "Greedy diversified direct/empty routes use exact solver validation");
}

void test_unavailable_and_ambiguous_routes_remain_distinct() {
  auto unavailable = solver_fixture::make_input(
      "tradeoff", SolverObjectiveKind::NominalWeightedMean);
  unavailable.route_candidates.front().candidates.clear();
  const auto missing = run_greedy_bridge(unavailable, 1'000);

  auto ambiguous = solver_fixture::make_input(
      "tradeoff", SolverObjectiveKind::NominalWeightedMean);
  ambiguous.route_candidates.front().candidates.push_back(
      ambiguous.route_candidates.front().candidates.front());
  const auto duplicate = run_greedy_bridge(ambiguous, 1'000);

  check(missing.greedy_status == MappingCandidateStatus::CandidateFound &&
            missing.projection_status ==
                GreedyProjectionStatus::RouteUnavailable &&
            !missing.candidate.has_value() &&
            duplicate.greedy_status == MappingCandidateStatus::CandidateFound &&
            duplicate.projection_status ==
                GreedyProjectionStatus::RouteAmbiguous &&
            !duplicate.candidate.has_value(),
        "Greedy bridge rejects unavailable and ambiguous routes distinctly");
}

void test_greedy_search_limit_status_is_preserved() {
  const auto input = solver_fixture::make_input(
      "tradeoff", SolverObjectiveKind::NominalWeightedMean);

  const auto result = run_greedy_bridge(input, 0);

  check(result.greedy_status == MappingCandidateStatus::SearchLimitReached &&
            result.projection_status ==
                GreedyProjectionStatus::NotAttempted &&
            result.path_exploration_limit_reached &&
            !result.candidate.has_value(),
        "Greedy bridge preserves bounded path search status");
}

}

int main() {
  test_supported_tiny_mapping_round_trips_exact_objective();
  test_diversified_direct_routes_round_trip_exactly();
  test_unavailable_and_ambiguous_routes_remain_distinct();
  test_greedy_search_limit_status_is_preserved();
  return failures == 0 ? 0 : 1;
}
