#include "mapping_path_comparison.hpp"

#include <cstddef>
#include <iostream>
#include <optional>

namespace {

using zonalsdv::ee::path_comparison::Config;
using zonalsdv::ee::path_comparison::FixtureKind;
using zonalsdv::ee::path_comparison::GuardStatus;
using zonalsdv::ee::path_comparison::LinkPath;
using zonalsdv::ee::path_comparison::SearchStatus;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_sparse_route_matches_original_reference() {
  Config config;
  config.fixture = FixtureKind::Sparse;
  const auto result = zonalsdv::ee::path_comparison::run(config);

  check(result.reference_guard.status == GuardStatus::Complete &&
            result.reference_guard.completed_paths == 1 &&
            result.original_reference.status == SearchStatus::PathFound &&
            result.bounded_bfs.status == SearchStatus::PathFound &&
            result.routes_equivalent == std::optional<bool>{true} &&
            !result.search_truncated &&
            result.original_reference.materialized_completed_path_count == 1 &&
            result.bounded_bfs.materialized_completed_path_count == 1,
        "sparse selected route matches complete original reference");
}

void test_dense_equal_hop_tie_preserves_link_order() {
  Config config;
  config.fixture = FixtureKind::Dense;
  config.middle_nodes = 4;
  config.seed = 19;
  const auto result = zonalsdv::ee::path_comparison::run(config);
  const auto first_sink_link =
      config.middle_nodes + config.middle_nodes * (config.middle_nodes - 1);

  check(result.reference_guard.status == GuardStatus::Complete &&
            result.reference_guard.completed_paths == 64 &&
            result.original_reference.selected_path ==
                std::optional<LinkPath>{{0, first_sink_link}} &&
            result.bounded_bfs.selected_path ==
                result.original_reference.selected_path &&
            result.routes_equivalent == std::optional<bool>{true} &&
            result.original_reference.materialized_completed_path_count == 64 &&
            result.bounded_bfs.materialized_completed_path_count == 1,
        "dense equal-hop tie retains stable seeded link-vector order");
}

void test_complete_no_path_is_compared() {
  Config config;
  config.fixture = FixtureKind::NoPath;
  const auto result = zonalsdv::ee::path_comparison::run(config);

  check(result.reference_guard.status == GuardStatus::Complete &&
            result.reference_guard.completed_paths == 0 &&
            result.original_reference.status == SearchStatus::NoPath &&
            result.bounded_bfs.status == SearchStatus::NoPath &&
            result.routes_equivalent == std::optional<bool>{true} &&
            !result.search_truncated,
        "complete no-path results are equivalent without truncation");
}

void test_reference_guard_never_compares_partial_result() {
  Config config;
  config.fixture = FixtureKind::Dense;
  config.middle_nodes = 4;
  config.maximum_reference_paths = 63;
  const auto result = zonalsdv::ee::path_comparison::run(config);

  check(result.reference_guard.status == GuardStatus::PathLimitReached &&
            result.reference_guard.completed_paths == 63 &&
            result.original_reference.status == SearchStatus::NotRun &&
            !result.original_reference.selected_path.has_value() &&
            result.original_reference.materialized_completed_path_count == 0 &&
            result.bounded_bfs.status == SearchStatus::PathFound &&
            !result.routes_equivalent.has_value() && result.search_truncated,
        "reference path guard skips original enumeration and equivalence");
}

}

int main() {
  test_sparse_route_matches_original_reference();
  test_dense_equal_hop_tie_preserves_link_order();
  test_complete_no_path_is_compared();
  test_reference_guard_never_compares_partial_result();
  return failures == 0 ? 0 : 1;
}
