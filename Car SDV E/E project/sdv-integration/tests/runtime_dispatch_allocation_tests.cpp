#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <thread>

thread_local int allocations_remaining = -1;
std::atomic<std::size_t> rejected_size{0};

void* operator new(std::size_t size) {
  if (allocations_remaining == 0) {
    rejected_size = size;
    throw std::bad_alloc{};
  }
  if (allocations_remaining > 0) --allocations_remaining;
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static DispatchResult enqueue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.dispatch_locked("svc", std::move(request), 100);
  }
  static void emit(VehicleServiceFramework& runtime, DispatchTelemetryOutcome outcome) {
    std::lock_guard lock(runtime.mutex_);
    runtime.record_dispatch_telemetry({0, 0, outcome, std::nullopt, std::nullopt,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt,
        DispatchWakeReason::NotApplicable, std::nullopt});
  }
};
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  const bool idle = mode == "idle" || mode == "idle_clock" || mode == "idle_admit";
  const bool long_id = mode == "id_copy" || mode == "event_copy" || mode == "disabled";
  const auto caller = std::this_thread::get_id();
  std::atomic<unsigned> worker_samples{0};
  std::mutex gate;
  std::condition_variable changed;
  bool idle_sampled = false;
  RuntimeOptions options;
  options.tracing_enabled = mode != "disabled";
  if (mode == "capacity") options.trace_capacity = 0;
  if (mode == "wait_clock") {
    options.policy = SchedulingPolicy::FixedLookaheadGuard;
    options.release_aware = ReleaseAwareOptions{100, 0, 10, 500};
    options.release_forecasts = {{100, 1000, 0, 0, {"a", 0, "run"}},
                                 {205, 1000, 0, 1, {"a", 1, "run"}}};
  }
  options.monotonic_clock = [&] {
    if (std::this_thread::get_id() == caller) return std::uint64_t{100};
    const auto count = worker_samples.fetch_add(1);
    if (mode == "wait_clock") {
      if (count == 0) return std::uint64_t{200};
      if (count == 1) return std::uint64_t{210};
      allocations_remaining = 0;
      return std::uint64_t{0};
    }
    if (idle && count == 0) {
      std::lock_guard lock(gate);
      idle_sampled = true;
      changed.notify_one();
    }
    if (count == 1) {
      allocations_remaining = mode == "event_copy" ? 1 : 0;
      if (mode == "idle_clock") return std::uint64_t{0};
    }
    return std::uint64_t{100};
  };
  VehicleServiceFramework runtime(options);
  if (mode == "wait" || mode == "capacity") {
    allocations_remaining = 0;
    bool threw = false;
    try {
      ForecastIndexTestAccess::emit(runtime, DispatchTelemetryOutcome::Wait);
      if (mode == "capacity") ForecastIndexTestAccess::emit(runtime, DispatchTelemetryOutcome::NoReadyIdle);
    } catch (const std::bad_alloc&) {
      threw = true;
    }
    allocations_remaining = -1;
    const auto counts = runtime.counts();
    assert(threw == (mode == "wait"));
    assert(counts.dispatch_telemetry_dropped == 1 &&
           counts.no_ready_idle_telemetry_dropped == (mode == "capacity" ? 1U : 0U));
    assert(runtime.dispatch_telemetry_snapshot().empty() && !counts.worker_allocation_failed);
    if (mode == "wait") assert(rejected_size == sizeof(DispatchTelemetryEvent));
    return 0;
  }
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start_paused());
  if (!idle) {
    const std::string task = long_id ? std::string(80, 'a') : "a";
    RuntimeRequest request{{{task, 0, "run"}, 100, 1000, std::nullopt}, 100, 0};
    assert(ForecastIndexTestAccess::enqueue(runtime, std::move(request)) == DispatchResult::Accepted);
  }
  assert(runtime.release_workers());
  if (idle) {
    std::unique_lock lock(gate);
    assert(changed.wait_for(lock, std::chrono::seconds{1}, [&] { return idle_sampled; }));
  }
  if (mode == "idle_admit") {
    RuntimeRequest request{{{"a", 0, "run"}, 100, 1000, std::nullopt}, 100, 0};
    assert(runtime.dispatch("svc", std::move(request)) == DispatchResult::Accepted);
    assert(!runtime.wait_idle(std::chrono::seconds{1}));
  } else if (!idle) {
    assert(!runtime.wait_idle(std::chrono::seconds{1}));
  }
  runtime.stop();
  const auto counts = runtime.counts();
  assert(counts.worker_allocation_failed && handled == 0 && runtime.terminal_outcomes().empty());
  const auto accepted = !idle || mode == "idle_admit" ? 1U : 0U;
  assert(counts.released == accepted && counts.unfinished_after_drain == accepted);
  assert(counts.deadline_miss_count == accepted);
  assert(counts.dispatch_telemetry_dropped == (!idle && mode != "disabled" ? 1U : 0U));
  assert(counts.no_ready_idle_telemetry_dropped == (idle ? 1U : 0U));
  assert(counts.clock_failed == (mode == "idle_clock" || mode == "wait_clock"));
  assert(counts.no_ready_idle_clock_unavailable == (mode == "idle_clock" ? 1U : 0U));
  assert(counts.dispatch_clock_unavailable == (mode == "wait_clock" ? 1U : 0U));
  assert(runtime.dispatch_telemetry_snapshot().empty());
  if (mode == "selected" || mode == "wait_clock" || idle) assert(rejected_size == sizeof(DispatchTelemetryEvent));
  else assert(rejected_size >= 81);
}
