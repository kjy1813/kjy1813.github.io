#include "sdv/runtime.hpp"

#include <chrono>
#include <utility>

namespace zonalsdv::sdv {
namespace {

std::uint64_t monotonic_now_ns() {
  const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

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
                                           const TraceStage stage) {
  if (!options_.tracing_enabled) return;
  if (trace_.size() >= options_.trace_capacity) {
    ++counts_.trace_dropped;
    return;
  }
  trace_.push_back(TraceEvent{id, stage, monotonic_now_ns()});
}

void VehicleServiceFramework::record_terminal(
    zonalsdv::common::TerminalOutcome outcome) {
  terminal_outcomes_.push_back(std::move(outcome));
}

}
