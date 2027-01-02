#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <new>
#include <string_view>

using namespace zonalsdv::sdv;

std::atomic<bool> reject_allocations{false};

void* operator new(std::size_t size) {
  if (reject_allocations.load()) throw std::bad_alloc{};
  if (void* memory = std::malloc(size)) return memory;
  throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static DispatchResult enqueue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.dispatch_locked("svc", std::move(request), 10);
  }
  static bool metadata(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.forecast_timestamps_trusted_;
  }
  static bool queue_trusted(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return !runtime.queue_.empty() && runtime.queue_.front().timestamp_trusted;
  }
  static bool forecast(VehicleServiceFramework& runtime, const ReleaseForecast& value) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.forecast_timestamp_trusted_locked(value);
  }
  static void trace(VehicleServiceFramework& runtime, const zonalsdv::common::JobId& id) {
    std::lock_guard lock(runtime.mutex_);
    runtime.record_trace(id, TraceStage::Enqueued);
  }
};
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  std::atomic<std::uint64_t> now{10};
  std::atomic<unsigned> clock_calls{0};
  RuntimeOptions options;
  options.monotonic_clock = [&] { ++clock_calls; return now.load(); };
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  options.tracing_enabled = mode == "trace";
  VehicleServiceFramework runtime(options);
  const TimestampOffsets offsets{-9, -9, 90, 20, -9, 90, -9};
  const auto issued = runtime.issue_timestamp_capability(offsets);
  assert(issued);
  const auto tag = std::make_shared<const TimestampCapability>(*issued);
  ReleaseForecast forecast{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000, tag};
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 1, 0, 10, 0, {}, tag};
  std::atomic<unsigned> handled{0};
  std::mutex handler_mutex;
  std::condition_variable handler_changed;
  bool entered = false;
  bool proceed = false;
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) {
    ++handled;
    if (mode == "active" || mode == "cross") {
      std::unique_lock lock(handler_mutex);
      entered = true;
      handler_changed.notify_all();
      handler_changed.wait(lock, [&] { return proceed; });
    }
  }));
  assert(runtime.start_paused());
  assert(runtime.configure_release_forecasts({forecast}));
  assert(ForecastIndexTestAccess::metadata(runtime));
  if (mode == "reverse") {
    assert(runtime.release_workers());
    now = 20;
    assert(runtime.issue_timestamp_capability(offsets));
    now = 15;
    assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::NotRunning);
    assert(runtime.counts().clock_failed && runtime.counts().released == 0);
    assert(!ForecastIndexTestAccess::forecast(runtime, forecast));
    runtime.stop();
    return 0;
  }
  if (mode == "trace") {
    now = 9;
    ForecastIndexTestAccess::trace(runtime, request.release.id);
    assert(runtime.counts().clock_failed && runtime.counts().trace_dropped == 1);
    assert(!ForecastIndexTestAccess::forecast(runtime, forecast));
    runtime.stop();
    return 0;
  }
  if (mode == "active" || mode == "cross") {
    assert(runtime.release_workers());
    if (mode == "cross") now = 20;
    assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
    {
      std::unique_lock lock(handler_mutex);
      assert(handler_changed.wait_for(lock, std::chrono::milliseconds{500}, [&] { return entered; }));
    }
    now = mode == "cross" ? 15 : 0;
    const auto calls_before_failure = clock_calls.load();
    assert(!runtime.issue_timestamp_capability(offsets));
    assert(clock_calls == calls_before_failure + 1);
    assert(!ForecastIndexTestAccess::forecast(runtime, forecast));
    now = 20;
    {
      std::lock_guard lock(handler_mutex);
      proceed = true;
    }
    handler_changed.notify_all();
    runtime.stop();
    const auto counts = runtime.counts();
    assert(counts.clock_failed && counts.released == 1 &&
           counts.unfinished_after_drain == 1 && counts.deadline_miss_count == 1);
    assert(runtime.terminal_outcomes().empty() && handled == 1);
    assert(!runtime.issue_timestamp_capability(offsets));
    return 0;
  }
  if (mode == "allocation") {
    reject_allocations = true;
    bool failed = false;
    try { runtime.stop(); } catch (const std::bad_alloc&) { failed = true; }
    reject_allocations = false;
    assert(!failed);
    assert(!ForecastIndexTestAccess::metadata(runtime));
    assert(!ForecastIndexTestAccess::forecast(runtime, forecast));
    return 0;
  }
  assert(ForecastIndexTestAccess::enqueue(runtime, request) == DispatchResult::Accepted);
  assert(ForecastIndexTestAccess::queue_trusted(runtime));
  if (mode == "offset") {
    auto invalid = offsets;
    invalid.release_ns = -11;
    assert(!runtime.issue_timestamp_capability(invalid));
    assert(ForecastIndexTestAccess::metadata(runtime));
    assert(ForecastIndexTestAccess::queue_trusted(runtime));
    assert(ForecastIndexTestAccess::forecast(runtime, forecast));
  } else {
    now = (mode == "zero" || mode == "allocation_clock") ? 0 : 9;
    if (mode == "allocation_clock") reject_allocations = true;
    assert(!runtime.issue_timestamp_capability(offsets));
    reject_allocations = false;
    now = 10;
    const auto counts = runtime.counts();
    assert(counts.clock_failed && counts.released == 1 &&
           counts.unfinished_after_drain == 1 && counts.deadline_miss_count == 1);
    assert(runtime.queue_depth() == 0 && runtime.terminal_outcomes().empty());
    assert(!runtime.release_workers());
  }
  runtime.stop();
  if (mode != "offset") assert(handled == 0);
}
