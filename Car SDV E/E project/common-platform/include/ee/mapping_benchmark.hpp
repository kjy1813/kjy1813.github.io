#pragma once

#include "ee/mapping.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee::benchmark {

inline constexpr const char* fixture_version = "ee03-small-placement-v1";

enum class Strategy {
  Manual,
  CapacityAware,
  CommunicationAware,
  ExhaustiveOracle,
};

struct SearchBounds {
  GreedySearchLimits greedy;
  ExhaustiveSearchLimits exhaustive;
};

struct Fixture {
  std::string topology_id;
  std::string topology_description;
  MappingProblem problem;
  FunctionMapping manual_mapping;
  std::uint64_t total_cpu_capacity_microcores{};
  std::uint64_t total_memory_capacity_bytes{};
  std::uint64_t total_directed_link_capacity_bytes_per_second{};
};

struct RunResult {
  std::string topology_id;
  Strategy strategy;
  MappingCandidateResult candidate;
  std::optional<MappingMetrics> metrics;
  std::uint64_t elapsed_ns{};
};

[[nodiscard]] SearchBounds search_bounds() noexcept;
[[nodiscard]] std::vector<Fixture> make_fixtures();
[[nodiscard]] RunResult run(const Fixture& fixture, Strategy strategy);
[[nodiscard]] const char* strategy_name(Strategy strategy) noexcept;
[[nodiscard]] const char* candidate_status_name(
    MappingCandidateStatus status) noexcept;
[[nodiscard]] const char* validation_status_name(
    MappingValidationStatus status) noexcept;

}
