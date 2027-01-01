#pragma once

#include "ee/mapping.hpp"
#include "mapping_path_comparison.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace zonalsdv::ee::greedy_comparison {

using Config = path_comparison::Config;
using FixtureKind = path_comparison::FixtureKind;
using GuardStatus = path_comparison::GuardStatus;
using RunOrder = path_comparison::RunOrder;

enum class MethodStatus {
  NotRun,
  Completed,
};

struct ReferenceGuardResult {
  GuardStatus status{GuardStatus::Complete};
  std::uint64_t elapsed_ns{};
  std::uint64_t exploration_steps{};
  std::uint64_t completed_paths{};
  std::size_t node_pairs_checked{};
};

struct MethodResult {
  MethodStatus status{MethodStatus::NotRun};
  MappingCandidateResult candidate;
  std::optional<MappingMetrics> metrics;
  std::uint64_t mapping_wall_elapsed_ns{};
  std::uint64_t routing_elapsed_ns{};
  std::uint64_t validation_evaluation_elapsed_ns{};
  std::uint64_t route_lookup_calls{};
  std::uint64_t materialized_completed_path_count{};
};

struct ComparisonResult {
  Config config;
  MappingProblem problem;
  ReferenceGuardResult reference_guard;
  MethodResult original_reference;
  MethodResult bounded_bfs;
  std::optional<bool> candidate_equivalent;
  std::optional<bool> assignments_equivalent;
  std::optional<bool> routes_equivalent;
  std::optional<bool> validation_equivalent;
  std::optional<bool> objective_equivalent;
  std::optional<bool> metrics_equivalent;
  bool comparison_complete{};
  bool search_truncated{};
};

[[nodiscard]] MappingProblem make_fixture(const Config& config);
[[nodiscard]] ComparisonResult run(const Config& config);
[[nodiscard]] const char* method_status_name(MethodStatus status) noexcept;

}
