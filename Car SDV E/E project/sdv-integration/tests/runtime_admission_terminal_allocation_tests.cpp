#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static std::size_t seen(const VehicleServiceFramework& runtime) { return runtime.seen_job_ids_.size(); }
  static std::size_t queued(const VehicleServiceFramework& runtime) { return runtime.queue_.size(); }
  static std::size_t released(const VehicleServiceFramework& runtime) { return runtime.counts_.released; }
  static std::size_t terminals(const VehicleServiceFramework& runtime) { return runtime.terminal_outcomes_.size(); }
};
}

thread_local const zonalsdv::sdv::VehicleServiceFramework* observed_runtime = nullptr;
thread_local std::size_t target_queue = 0;
thread_local std::size_t target_terminals = 0;
thread_local bool injection_active = false;
std::atomic<unsigned> injected{0};

void* operator new(std::size_t size) {
  if (observed_runtime && injection_active &&
      zonalsdv::sdv::ForecastIndexTestAccess::seen(*observed_runtime) == 3 &&
      zonalsdv::sdv::ForecastIndexTestAccess::released(*observed_runtime) == 2 &&
      zonalsdv::sdv::ForecastIndexTestAccess::queued(*observed_runtime) == target_queue &&
      zonalsdv::sdv::ForecastIndexTestAccess::terminals(*observed_runtime) == target_terminals) {
    ++injected;
    throw std::bad_alloc{};
  }
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

DispatchResult send(VehicleServiceFramework& runtime, const BatchDispatchItem& item, bool scalar) {
  if (scalar) return runtime.dispatch(item.service_id, item.request);
  const auto result = runtime.dispatch_same_release_batch({item});
  assert(result.size() == 1);
  return result[0];
}

int main(int argc, char** argv) {
  assert(argc == 3);
  const std::string_view stage{argv[1]};
  const std::string_view arm{argv[2]};
  const bool reclamation = stage == "reclaim_terminal" || stage == "reclaim_trace";
  const bool trace_failure = stage == "full_trace" || stage == "reclaim_trace";
  const bool fifo = arm == "fifo_scalar" || arm == "fifo_batch";
  const bool scalar = arm == "fifo_scalar";
  const std::string task = trace_failure ? std::string(80, 'a') : "a";
  std::atomic<std::uint64_t> now{100};
  std::atomic<bool> arm_injection{false};
  std::mutex gate;
  std::condition_variable changed;
  bool handler_entered = false;
  bool release_handler = false;
  std::atomic<unsigned> handled{0};
  RuntimeOptions options;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.monotonic_clock = [&] {
    if (arm_injection) injection_active = true;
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
    if (request.release.id.sequence == 0) {
      std::unique_lock lock(gate);
      handler_entered = true;
      changed.notify_all();
      assert(changed.wait_for(lock, std::chrono::seconds{2}, [&] { return release_handler; }));
    }
  }));
  assert(runtime.start_paused());
  std::vector<BatchDispatchItem> items;
  if (fifo) {
    for (std::size_t index = 0; index < 3; ++index) {
      const auto ttl = reclamation && index == 1 ? std::optional<std::uint64_t>{150} : std::nullopt;
      items.push_back({"svc", {{{task, index, "run"}, 100, 1000, ttl}, 100, 0, 10, index}});
    }
  } else {
    const auto origin = runtime.issue_timestamp_origin();
    assert(origin);
    std::vector<ReleaseForecast> forecasts;
    for (std::size_t index = 0; index < 3; ++index) {
      const auto ttl_offset = reclamation && index == 1 ? std::optional<std::int64_t>{50} : std::nullopt;
      const auto ttl = reclamation && index == 1 ? std::optional<std::uint64_t>{150} : std::nullopt;
      const auto plan = runtime.issue_timestamp_plan(*origin, {0, 900, ttl_offset}, {{task, index, "run"}, index});
      assert(plan);
      const auto event = runtime.issue_timestamp_event(*plan);
      assert(event);
      forecasts.push_back({100, 1000, 10, index, {task, index, "run"}, 100, 1000,
                           std::make_shared<const TimestampCapability>(plan->forecast())});
      items.push_back({"svc", {{{task, index, "run"}, 100, 1000, ttl}, 100, 0, 10, index,
                               {}, std::make_shared<const TimestampCapability>(*event)}});
    }
    assert(runtime.configure_release_forecasts(forecasts, {{task, "run", 100, 1000, 900, 3, 3, 10}}));
  }
  assert(runtime.release_workers());
  assert(send(runtime, items[0], scalar) == DispatchResult::Accepted);
  {
    std::unique_lock lock(gate);
    assert(changed.wait_for(lock, std::chrono::seconds{2}, [&] { return handler_entered; }));
  }
  assert(send(runtime, items[1], scalar) == DispatchResult::Accepted);
  if (reclamation) now = 200;
  target_queue = stage == "reclaim_trace" ? 0 : 1;
  target_terminals = trace_failure ? 1 : 0;
  observed_runtime = &runtime;
  arm_injection = true;
  const auto failed = send(runtime, items[2], scalar);
  observed_runtime = nullptr;
  injection_active = false;
  arm_injection = false;
  assert(failed == DispatchResult::AllocationFailure && injected == 1);
  const auto after_failure = runtime.counts();
  const bool committed_reclaim = stage == "reclaim_trace";
  assert(after_failure.released == 2 && after_failure.expired_before_work == (committed_reclaim ? 1U : 0U));
  assert(after_failure.dropped == 0 && after_failure.trace_dropped == (trace_failure ? 1U : 0U));
  assert(runtime.terminal_outcomes().size() == (committed_reclaim ? 1U : 0U));
  const auto retried = send(runtime, items[2], scalar);
  assert(retried == (reclamation ? DispatchResult::Accepted : DispatchResult::QueueFull));
  {
    std::lock_guard lock(gate);
    release_handler = true;
  }
  changed.notify_all();
  assert(runtime.wait_idle(std::chrono::seconds{2}));
  runtime.stop();
  const auto final_counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  assert(final_counts.released == 3 && final_counts.completed_on_time == 2 &&
         final_counts.deadline_miss_count == 1 && final_counts.unfinished_after_drain == 0 &&
         handled == 2 && terminals.size() == 3);
  assert(final_counts.expired_before_work == (reclamation ? 1U : 0U));
  assert(final_counts.queue_full == (reclamation ? 0U : 1U));
}
