#include "sdv/runtime.hpp"

#ifdef SDV_PHASE_PROFILE
#include "sdv/diagnostic_phase_profile.hpp"
#else
#define SDV_PROFILE_SCOPE(name) ((void)0)
#endif

#include <ctime>
#include <limits>
#include <optional>
#include <utility>

namespace zonalsdv::sdv {

std::optional<std::uint64_t> thread_cpu_now_ns() noexcept {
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

std::vector<FreshnessCheck>
VehicleServiceFramework::freshness_checks_snapshot() const {
  std::lock_guard lock(mutex_);
  return freshness_checks_;
}

std::size_t VehicleServiceFramework::queue_depth() const {
  std::lock_guard lock(mutex_);
  return queue_.size();
}

std::vector<TraceEvent> VehicleServiceFramework::trace_snapshot() const {
  std::lock_guard lock(mutex_);
  return trace_;
}

std::vector<DispatchTelemetryEvent>
VehicleServiceFramework::dispatch_telemetry_snapshot() const {
  std::lock_guard lock(mutex_);
  return dispatch_telemetry_;
}

void VehicleServiceFramework::record_trace(const zonalsdv::common::JobId& id,
                                              const TraceStage stage,
                                              const std::optional<std::uint64_t> enqueue_order,
                                              const std::optional<std::size_t> worker_index,
                                               const std::optional<std::uint64_t> timestamp_ns,
                                               const std::optional<std::uint64_t> decision_started_ns,
                                               const std::optional<std::uint64_t> decision_completed_ns,
                                               const std::optional<std::uint64_t>*
                                                   thread_cpu_timestamp_ns) {
  SDV_PROFILE_SCOPE(Trace);
  if (!options_.tracing_enabled) return;
  if (trace_.size() >= options_.trace_capacity) {
    ++counts_.trace_dropped;
    return;
  }
  const auto trace_timestamp_ns = timestamp_ns.has_value()
                                      ? *timestamp_ns
                                      : current_time_ns();
  if (trace_timestamp_ns == 0) {
    ++counts_.trace_dropped;
    return;
  }
  const auto worker_cpu_timestamp = !worker_index
      ? std::optional<std::uint64_t>{}
      : thread_cpu_timestamp_ns != nullptr
          ? *thread_cpu_timestamp_ns
          : options_.thread_cpu_clock();
  trace_.push_back(TraceEvent{id,
                              stage,
                              trace_timestamp_ns,
                              worker_cpu_timestamp,
                              next_trace_event_sequence_++,
                              enqueue_order,
                               worker_index,
                               queue_.size(),
                               active_workers_,
                               decision_started_ns,
                               decision_completed_ns});
}

void VehicleServiceFramework::record_terminal(
    zonalsdv::common::TerminalOutcome outcome) {
  terminal_outcomes_.push_back(std::move(outcome));
}

void VehicleServiceFramework::record_dispatch_telemetry(
    DispatchTelemetryEvent event) {
  SDV_PROFILE_SCOPE(DispatchTelemetry);
  if (!options_.tracing_enabled) return;
  if (dispatch_telemetry_.size() >= options_.trace_capacity) {
    if (event.outcome == DispatchTelemetryOutcome::NoReadyIdle) {
      ++counts_.no_ready_idle_telemetry_dropped;
    } else {
      ++counts_.dispatch_telemetry_dropped;
    }
    return;
  }
  event.event_sequence = next_dispatch_event_sequence_++;
  dispatch_telemetry_.push_back(std::move(event));
}

}
