#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static std::size_t seen(const VehicleServiceFramework& runtime) { return runtime.seen_job_ids_.size(); }
  static std::size_t queued(const VehicleServiceFramework& runtime) { return runtime.queue_.size(); }
  static std::size_t released(const VehicleServiceFramework& runtime) { return runtime.counts_.released; }
  static std::size_t terminals(const VehicleServiceFramework& runtime) { return runtime.terminal_outcomes_.size(); }
  static bool observed(VehicleServiceFramework& runtime, std::size_t index) {
    std::lock_guard lock(runtime.mutex_);
    const auto position = runtime.release_forecast_positions_.find(index);
    return position != runtime.release_forecast_positions_.end() &&
        !runtime.forecast_actual_observed_.empty() && runtime.forecast_actual_observed_[position->second];
  }
};
}

thread_local const zonalsdv::sdv::VehicleServiceFramework* observed_runtime = nullptr;
thread_local std::size_t trigger_seen = 0;
thread_local std::size_t trigger_queued = 0;
thread_local std::size_t trigger_released = 0;
thread_local std::size_t trigger_terminals = 0;
thread_local bool injection_active = false;
std::atomic<unsigned> injected{0};

void* operator new(std::size_t size) {
  if (observed_runtime && injection_active &&
      zonalsdv::sdv::ForecastIndexTestAccess::seen(*observed_runtime) == trigger_seen &&
      zonalsdv::sdv::ForecastIndexTestAccess::queued(*observed_runtime) == trigger_queued &&
      zonalsdv::sdv::ForecastIndexTestAccess::released(*observed_runtime) == trigger_released &&
      zonalsdv::sdv::ForecastIndexTestAccess::terminals(*observed_runtime) == trigger_terminals) {
    ++injected;
    throw std::bad_alloc{};
  }
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

int main(int argc, char** argv) {
  assert(argc == 4);
  const std::string_view stage{argv[1]};
  const std::string_view arm{argv[2]};
  const bool partial = std::string_view{argv[3]} == "partial";
  const bool expired = stage == "expired_terminal" || stage == "expired_trace";
  const bool reserve_failure = stage == "reserve";
  const bool fifo = arm == "fifo_scalar" || arm == "fifo_batch";
  const bool scalar = arm == "fifo_scalar";
  assert(!scalar || !partial);
  const std::size_t job_count = partial ? 3 : 1;
  const std::string task = stage == "trace" || stage == "expired_trace" ? std::string(80, 'a') : "a";
  const auto caller = std::this_thread::get_id();
  bool arm_next_call = false;
  std::mutex gate;
  std::condition_variable changed;
  bool idle = false;
  bool handler_entered = false;
  bool release_handler = false;
  std::atomic<unsigned> handled{0};
  std::atomic<std::uint64_t> now{100};
  RuntimeOptions options;
  options.queue_capacity = 3;
  options.tracing_enabled = true;
  options.monotonic_clock = [&] {
    if (std::this_thread::get_id() == caller && arm_next_call) {
      injection_active = true;
    } else if (std::this_thread::get_id() != caller) {
      std::lock_guard lock(gate);
      if (!idle) { idle = true; changed.notify_all(); }
    }
    return now.load();
  };
  if (!fifo) {
    options.policy = SchedulingPolicy::Pcas;
    options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
    if (arm == "l3") options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  }
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", [&](const RuntimeRequest& request) {
    ++handled;
    if (partial && request.release.id.sequence == 0) {
      std::unique_lock lock(gate);
      handler_entered = true;
      changed.notify_all();
      assert(changed.wait_for(lock, std::chrono::seconds{2}, [&] { return release_handler; }));
    }
  }));
  assert(runtime.start_paused());
  std::vector<BatchDispatchItem> items;
  if (fifo) {
    for (std::size_t index = 0; index < job_count; ++index) {
      items.push_back({"svc", {{{task, index, "run"}, 100, 1000,
          expired ? std::optional<std::uint64_t>{150} : std::nullopt}, 100, 0, 10, index}});
    }
  } else {
    const auto origin = runtime.issue_timestamp_origin();
    assert(origin);
    std::vector<ReleaseForecast> forecasts;
    for (std::size_t index = 0; index < job_count; ++index) {
      const auto plan = runtime.issue_timestamp_plan(*origin, {0, 900, expired ? std::optional<std::int64_t>{50} : std::nullopt}, {{task, index, "run"}, index});
      assert(plan);
      const auto event = runtime.issue_timestamp_event(*plan);
      assert(event);
      forecasts.push_back({100, 1000, 10, index, {task, index, "run"}, 100, 1000,
                           std::make_shared<const TimestampCapability>(plan->forecast())});
      items.push_back({"svc", {{{task, index, "run"}, 100, 1000,
                               expired ? std::optional<std::uint64_t>{150} : std::nullopt}, 100, 0, 10, index,
                               {}, std::make_shared<const TimestampCapability>(*event)}});
    }
    assert(runtime.configure_release_forecasts(forecasts, {{task, "run", 100, 1000, 900, job_count, job_count, 10}}));
  }
  const auto retry_items = items;
  assert(runtime.release_workers());
  {
    std::unique_lock lock(gate);
    assert(changed.wait_for(lock, std::chrono::seconds{2}, [&] { return idle; }));
  }
  if (expired) now = 200;
  trigger_seen = stage == "ledger" || reserve_failure ? (partial ? 1 : 0) : (partial ? 2 : 1);
  trigger_queued = (partial ? 1 : 0) + (stage == "trace" ? 1 : 0);
  trigger_released = partial ? 1 : 0;
  trigger_terminals = stage == "expired_trace" ? 1 : 0;
  observed_runtime = &runtime;
  arm_next_call = true;
  if (reserve_failure) injection_active = true;
  std::vector<DispatchResult> result;
  auto scalar_result = DispatchResult::NotRunning;
  bool threw = false;
  try {
    if (scalar) scalar_result = runtime.dispatch("svc", std::move(items[0].request));
    else result = runtime.dispatch_same_release_batch(std::move(items));
  } catch (const std::bad_alloc&) {
    threw = true;
  }
  observed_runtime = nullptr;
  injection_active = false;
  arm_next_call = false;
  if (scalar && !threw) result.push_back(scalar_result);
  if (threw && !reserve_failure) {
    const auto counts = runtime.counts();
    std::fprintf(stderr, "bad_alloc escaped: released=%zu queued=%zu trace_dropped=%zu\n",
                 counts.released, runtime.queue_depth(), counts.trace_dropped);
  }
  assert(threw == reserve_failure && injected == 1);
  if (!reserve_failure) assert(result.size() == job_count);
  if (partial) {
    assert(result[0] == DispatchResult::Accepted && result[1] == DispatchResult::AllocationFailure &&
           result[2] == DispatchResult::NotAttempted);
    std::unique_lock lock(gate);
    assert(changed.wait_for(lock, std::chrono::seconds{2}, [&] { return handler_entered; }));
  } else if (!reserve_failure) {
    assert(result[0] == DispatchResult::AllocationFailure);
  }
  const auto failed_counts = runtime.counts();
  assert(failed_counts.released == (partial ? 1U : 0U) &&
         failed_counts.trace_dropped == (stage == "trace" || stage == "expired_trace" ? 1U : 0U));
  const auto before_retry = runtime.trace_snapshot();
  for (const auto& event : before_retry) {
    if (event.stage == TraceStage::Enqueued) assert(event.id.sequence != (partial ? 1U : 0U));
    if (expired) assert(event.stage != TraceStage::ExpiredBeforeWork);
  }
  if (!fifo) {
    assert(!ForecastIndexTestAccess::observed(runtime, partial ? 1 : 0));
    if (partial) assert(!ForecastIndexTestAccess::observed(runtime, 2));
  }
  std::vector<BatchDispatchItem> retry;
  for (std::size_t index = partial ? 1 : 0; index < job_count; ++index) retry.push_back(retry_items[index]);
  if (scalar) {
    assert(runtime.dispatch("svc", std::move(retry[0].request)) ==
           (expired ? DispatchResult::Expired : DispatchResult::Accepted));
  } else {
    const auto retried = runtime.dispatch_same_release_batch(std::move(retry));
    assert(retried.size() == (partial ? 2U : 1U));
    for (const auto value : retried) assert(value == (expired ? DispatchResult::Expired : DispatchResult::Accepted));
  }
  if (partial) {
    std::lock_guard lock(gate);
    release_handler = true;
    changed.notify_all();
  }
  assert(runtime.wait_idle(std::chrono::seconds{2}));
  if (scalar) {
    assert(runtime.dispatch("svc", retry_items[0].request) == DispatchResult::DuplicateJob);
  } else {
    const auto duplicate = runtime.dispatch_same_release_batch({retry_items[partial ? 1 : 0]});
    assert(duplicate.size() == 1 && duplicate[0] == DispatchResult::DuplicateJob);
  }
  runtime.stop();
  const auto final_counts = runtime.counts();
  assert(final_counts.released == job_count && final_counts.completed_on_time == (expired ? 0U : job_count) &&
         final_counts.expired_before_work == (expired ? job_count : 0U) &&
         final_counts.unfinished_after_drain == 0 && handled == (expired ? 0U : job_count) &&
         runtime.terminal_outcomes().size() == job_count);
  const auto trace = runtime.trace_snapshot();
  std::size_t enqueued = 0;
  for (const auto& event : trace) {
    if (event.stage == TraceStage::Enqueued) {
      assert(event.enqueue_order == event.id.sequence);
      ++enqueued;
    }
  }
  assert(enqueued == (expired ? 0U : job_count));
  if (arm == "l3" && partial) assert(final_counts.mts_eq_temporal_uses > 0);
}
