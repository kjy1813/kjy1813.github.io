#include "mapping_greedy_comparison.hpp"

#include <array>
#include <iostream>
#include <optional>

namespace {

using zonalsdv::ee::MappingCandidateStatus;
using zonalsdv::ee::greedy_comparison::Config;
using zonalsdv::ee::greedy_comparison::FixtureKind;
using zonalsdv::ee::greedy_comparison::GuardStatus;
using zonalsdv::ee::greedy_comparison::MethodStatus;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool all_equivalent(
    const zonalsdv::ee::greedy_comparison::ComparisonResult& result) {
  return result.candidate_equivalent == std::optional<bool>{true} &&
         result.assignments_equivalent == std::optional<bool>{true} &&
         result.routes_equivalent == std::optional<bool>{true} &&
         result.validation_equivalent == std::optional<bool>{true} &&
         result.objective_equivalent == std::optional<bool>{true} &&
         result.metrics_equivalent == std::optional<bool>{true};
}

void test_complete_sparse_and_dense_scales_match() {
  bool complete = true;
  for (const auto fixture :
       std::array<FixtureKind, 2>{FixtureKind::Sparse, FixtureKind::Dense}) {
    for (const auto middle_nodes : std::array<std::size_t, 2>{4, 5}) {
      Config config;
      config.fixture = fixture;
      config.middle_nodes = middle_nodes;
      config.seed = 19;
      config.maximum_reference_paths = 100'000;
      config.maximum_guard_steps = 10'000'000;
      config.maximum_bfs_steps = 1'000'000;
      const auto result = zonalsdv::ee::greedy_comparison::run(config);
      complete =
          complete && result.reference_guard.status == GuardStatus::Complete &&
          result.reference_guard.node_pairs_checked ==
              result.problem.nodes.size() * result.problem.nodes.size() &&
          result.original_reference.status == MethodStatus::Completed &&
          result.bounded_bfs.status == MethodStatus::Completed &&
          result.original_reference.candidate.status ==
              MappingCandidateStatus::CandidateFound &&
          result.bounded_bfs.candidate.status ==
              MappingCandidateStatus::CandidateFound &&
          result.original_reference.route_lookup_calls > 0 &&
          result.bounded_bfs.route_lookup_calls ==
              result.original_reference.route_lookup_calls &&
          result.original_reference.metrics.has_value() &&
          result.bounded_bfs.metrics.has_value() && all_equivalent(result) &&
          result.comparison_complete && !result.search_truncated;
    }
  }
  check(complete,
        "reference and BFS full greedy outputs match across sparse/dense scales");
}

void test_dense_reference_materializes_more_paths() {
  Config config;
  config.fixture = FixtureKind::Dense;
  config.middle_nodes = 5;
  config.seed = 7;
  config.maximum_reference_paths = 100'000;
  config.maximum_guard_steps = 10'000'000;
  const auto result = zonalsdv::ee::greedy_comparison::run(config);

  check(result.comparison_complete && all_equivalent(result) &&
            result.original_reference.materialized_completed_path_count >
                result.bounded_bfs.materialized_completed_path_count,
        "dense full mapping preserves output while reference retains more paths");
}

void test_guard_failure_never_runs_reference_or_proves_equivalence() {
  Config config;
  config.fixture = FixtureKind::Dense;
  config.middle_nodes = 4;
  config.maximum_reference_paths = 1;
  const auto result = zonalsdv::ee::greedy_comparison::run(config);

  check(result.reference_guard.status == GuardStatus::PathLimitReached &&
            result.original_reference.status == MethodStatus::NotRun &&
            result.bounded_bfs.status == MethodStatus::Completed &&
            !result.candidate_equivalent.has_value() &&
            !result.assignments_equivalent.has_value() &&
            !result.routes_equivalent.has_value() &&
            !result.validation_equivalent.has_value() &&
            !result.objective_equivalent.has_value() &&
            !result.metrics_equivalent.has_value() &&
            !result.comparison_complete && result.search_truncated,
        "failed reference preflight is truncated and never an equivalence proof");
}

void test_bfs_truncation_never_proves_equivalence() {
  Config config;
  config.fixture = FixtureKind::Sparse;
  config.middle_nodes = 4;
  config.maximum_bfs_steps = 0;
  const auto result = zonalsdv::ee::greedy_comparison::run(config);

  check(result.reference_guard.status == GuardStatus::Complete &&
            result.original_reference.status == MethodStatus::Completed &&
            result.bounded_bfs.status == MethodStatus::Completed &&
            result.bounded_bfs.candidate.status ==
                MappingCandidateStatus::SearchLimitReached &&
            !result.candidate_equivalent.has_value() &&
            !result.comparison_complete && result.search_truncated,
        "BFS truncation remains incomplete instead of proving mismatch");
}

}

int main() {
  test_complete_sparse_and_dense_scales_match();
  test_dense_reference_materializes_more_paths();
  test_guard_failure_never_runs_reference_or_proves_equivalence();
  test_bfs_truncation_never_proves_equivalence();
  return failures == 0 ? 0 : 1;
}
