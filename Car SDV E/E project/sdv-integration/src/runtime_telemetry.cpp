#include "sdv/runtime.hpp"

#include <ctime>
#include <limits>
#include <optional>
#include <utility>

namespace zonalsdv::sdv {
namespace {

std::optional<std::uint64_t> thread_cpu_now_ns() {
  timespec timestamp{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &timestamp) != 0 ||
      timestamp.tv_sec < 0 || timestamp.tv_nsec < 0 ||
      timestamp.tv_nsec >= 1'000'000'000L) {
    return std::nullopt;
  }
  const auto seconds = static_cast<std::uint64_t>(timestamp.tv_sec);
  if (seconds > std::numeric_limits<std::uint64_t>::max() /
                    1'000'000'000ULL) {
    return std::nullopt;
  }
  return seconds * 1'000'000'000ULL +
         static_cast<std::uint64_t>(timestamp.tv_nsec);
}

}

std::uint64_t monotonic_now_ns() noexcept {
  timespec timestamp{};
  if (clock_gettime(CLOCK_MONOTONIC, &timestamp) != 0 ||
      timestamp.tv_sec < 0 || timestamp.tv_nsec < 0 ||
      timestamp.tv_nsec >= 1'000'000'000L) {
    return 0;
  }
  const auto seconds = static_cast<std::uint64_t>(timestamp.tv_sec);
  if (seconds > std::numeric_limits<std::uint64_t>::max() /
                    1'000'000'000ULL) {
    return 0;
  }
  return seconds * 1'000'000'000ULL +
         static_cast<std::uint64_t>(timestamp.tv_nsec);
}

RuntimeCounts VehicleServiceFramework::counts() const {
  std::lock_guard lock(mutex_);
  return counts_;
}

std::vector<zonalsdv::common::TerminalOutcome>
VehicleServiceFramework::terminal_outcomes() const {
  std::lock_guard lock(mutex_);
  return terminal_outcomes_;
}

std::size_t VehicleServiceFramework::queue_depth() const {
  std::lock_guard lock(mutex_);
  return queue_.size();
}

std::vector<TraceEvent> VehicleServiceFramework::trace_snapshot() const {
  std::lock_guard lock(mutex_);
  return trace_;
}

void VehicleServiceFramework::record_trace(const zonalsdv::common::JobId& id,
                                            const TraceStage stage,
                                            const std::optional<std::uint64_t> enqueue_order,
                                            const std::optional<std::size_t> worker_index) {
  if (!options_.tracing_enabled) return;
  if (trace_.size() >= options_.trace_capacity) {
    ++counts_.trace_dropped;
    return;
  }
  trace_.push_back(TraceEvent{id,
                              stage,
                              monotonic_now_ns(),
                              worker_index ? thread_cpu_now_ns() : std::nullopt,
                              next_trace_event_sequence_++,
                              enqueue_order,
                              worker_index,
                              queue_.size(),
                              active_workers_});
}

void VehicleServiceFramework::record_terminal(
    zonalsdv::common::TerminalOutcome outcome) {
  terminal_outcomes_.push_back(std::move(outcome));
}

}
