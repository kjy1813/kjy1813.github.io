#pragma once

#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <optional>

namespace zonalsdv::ee::solver_bridge {

using BridgeClock = std::chrono::steady_clock;

enum class BudgetEnforcement {
  CooperativeBetweenWorkUnits,
  CooperativePreAlgorithmOnly,
};

struct BridgeTiming {
  explicit BridgeTiming(BridgeClock::time_point started)
      : process_started(started) {}

  BridgeClock::time_point process_started;
  std::optional<BridgeClock::time_point> options_parsed;
  std::optional<BridgeClock::time_point> model_ready;
  std::optional<BridgeClock::time_point> algorithm_started;
  std::optional<BridgeClock::time_point> algorithm_finished;
  BudgetEnforcement budget_enforcement{
      BudgetEnforcement::CooperativeBetweenWorkUnits};
  bool budget_exhausted_before_algorithm{};
};

[[nodiscard]] std::uint64_t elapsed_ns(
    BridgeClock::time_point started, BridgeClock::time_point finished);

[[nodiscard]] std::uint64_t remaining_algorithm_time_ns(
    std::uint64_t inner_limit_ns,
    std::optional<std::uint64_t> end_to_end_limit_ns,
    std::uint64_t elapsed_before_algorithm_ns);

[[nodiscard]] std::optional<std::uint64_t> end_to_end_limit_ns(
    std::optional<std::uint64_t> limit_ms);

[[nodiscard]] std::uint64_t begin_algorithm(
    BridgeTiming& timing, std::optional<std::uint64_t> limit_ms,
    std::uint64_t inner_limit_ns);

void finish_algorithm(BridgeTiming& timing);

void write_timing(const BridgeTiming& timing,
                  std::optional<std::uint64_t> limit_ms,
                  std::ostream& output);

}
