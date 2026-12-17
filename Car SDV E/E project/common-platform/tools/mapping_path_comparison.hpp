#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace zonalsdv::ee::path_comparison {

inline constexpr const char* reference_source_commit =
    "0d66168d8acc9e0388e8987b454da70905ad1b87";
inline constexpr std::size_t maximum_middle_nodes = 8;
inline constexpr std::uint64_t maximum_reference_path_limit = 1'000'000;
inline constexpr std::uint64_t maximum_exploration_step_limit = 50'000'000;

using LinkPath = std::vector<std::size_t>;

enum class FixtureKind {
  Sparse,
  Dense,
  NoPath,
};

enum class RunOrder {
  ReferenceFirst,
  BfsFirst,
};

enum class GuardStatus {
  Complete,
  PathLimitReached,
  StepLimitReached,
};

enum class SearchStatus {
  NotRun,
  PathFound,
  NoPath,
  StepLimitReached,
};

struct Config {
  FixtureKind fixture{FixtureKind::Sparse};
  std::size_t middle_nodes{4};
  std::uint64_t seed{7};
  std::uint64_t maximum_reference_paths{10'000};
  std::uint64_t maximum_guard_steps{1'000'000};
  std::uint64_t maximum_bfs_steps{1'000'000};
  RunOrder order{RunOrder::ReferenceFirst};
};

struct GuardResult {
  GuardStatus status{GuardStatus::Complete};
  std::uint64_t elapsed_ns{};
  std::uint64_t exploration_steps{};
  std::uint64_t completed_paths{};
};

struct MethodResult {
  SearchStatus status{SearchStatus::NotRun};
  std::optional<LinkPath> selected_path;
  std::uint64_t elapsed_ns{};
  std::uint64_t exploration_steps{};
  std::uint64_t materialized_completed_path_count{};
};

struct ComparisonResult {
  Config config;
  MappingProblem problem;
  GuardResult reference_guard;
  MethodResult original_reference;
  MethodResult bounded_bfs;
  std::optional<bool> routes_equivalent;
  bool search_truncated{};
};

[[nodiscard]] MappingProblem make_fixture(const Config& config);
[[nodiscard]] ComparisonResult run(const Config& config);
[[nodiscard]] const char* fixture_name(FixtureKind fixture) noexcept;
[[nodiscard]] const char* run_order_name(RunOrder order) noexcept;
[[nodiscard]] const char* guard_status_name(GuardStatus status) noexcept;
[[nodiscard]] const char* search_status_name(SearchStatus status) noexcept;

}
