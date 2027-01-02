#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <thread>

thread_local bool reject_worker_allocation = false;
thread_local int successful_allocations_left = -1;

void* operator new(std::size_t size) {
  if (reject_worker_allocation) throw std::bad_alloc{};
  if (successful_allocations_left == 0) throw std::bad_alloc{};
  if (successful_allocations_left > 0) --successful_allocations_left;
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static std::size_t active(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.active_workers_;
  }
};
}

int main(int argc, char** argv) {
  assert(argc == 3);
  const std::string_view stage{argv[1]};
  const std::string_view arm{argv[2]};
  const auto caller = std::this_thread::get_id();
  std::atomic<bool> admitted{false};
  std::atomic<unsigned> handled{0};
  const std::string task = stage == "terminal" ? "t" : std::string(80, 'a');
  RuntimeOptions options;
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  if (arm == "l0") options.mts_eq_level = MtsEqLevel::Reference;
  if (arm == "l3") options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  options.tracing_enabled = stage == "trace" || stage == "postterminal";
  options.monotonic_clock = [&] {
    if (std::this_thread::get_id() == caller) admitted = true;
    else if (stage == "selection" && admitted.load()) reject_worker_allocation = true;
    return std::uint64_t{100};
  };
  options.thread_cpu_clock = [&]() -> std::optional<std::uint64_t> {
    if (stage == "trace") reject_worker_allocation = true;
    return 7;
  };
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) {
    ++handled;
    if (stage == "terminal") reject_worker_allocation = true;
    if (stage == "postterminal") successful_allocations_left = 2;
  }));
  assert(runtime.start_paused());
  const auto origin = runtime.issue_timestamp_origin();
  assert(origin);
  const auto first_plan = runtime.issue_timestamp_plan(*origin, {0, 900, std::nullopt}, {{task, 0, "run"}, 0});
  const auto second_plan = runtime.issue_timestamp_plan(*origin, {0, 900, std::nullopt}, {{task, 1, "run"}, 1});
  assert(first_plan && second_plan);
  const auto first_event = runtime.issue_timestamp_event(*first_plan);
  const auto second_event = runtime.issue_timestamp_event(*second_plan);
  assert(first_event && second_event);
  const auto first_forecast = std::make_shared<const TimestampCapability>(first_plan->forecast());
  const auto second_forecast = std::make_shared<const TimestampCapability>(second_plan->forecast());
  const auto first_tag = std::make_shared<const TimestampCapability>(*first_event);
  const auto second_tag = std::make_shared<const TimestampCapability>(*second_event);
  assert(runtime.configure_release_forecasts(
      {{100, 1000, 10, 0, {task, 0, "run"}, 100, 1000, first_forecast},
       {100, 1000, 10, 1, {task, 1, "run"}, 100, 1000, second_forecast}},
      {{task, "run", 100, 1000, 900, 2, 2, 10}}));
  assert(runtime.release_workers());
  RuntimeRequest first{{{task, 0, "run"}, 100, 1000, std::nullopt}, 100, 0, 10, 0, {}, first_tag};
  RuntimeRequest second{{{task, 1, "run"}, 100, 1000, std::nullopt}, 100, 0, 10, 1, {}, second_tag};
  const auto result = runtime.dispatch_same_release_batch({{"svc", first}, {"svc", second}});
  assert(result.size() == 2 && result[0] == DispatchResult::Accepted && result[1] == DispatchResult::Accepted);
  assert(!runtime.wait_idle(std::chrono::milliseconds{1000}));
  runtime.stop();
  const auto counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  const bool committed = stage == "postterminal";
  assert(counts.released == 2 && counts.unfinished_after_drain == (committed ? 1U : 2U) &&
         counts.deadline_miss_count == (committed ? 1U : 2U) &&
         !counts.clock_failed && counts.worker_allocation_failed);
  assert(counts.completed_on_time == (committed ? 1U : 0U) && terminals.size() == (committed ? 1U : 0U));
  if (committed) assert(terminals[0].id.sequence == 0 && terminals[0].terminal_ns == 100);
  assert(ForecastIndexTestAccess::active(runtime) == 0 && runtime.queue_depth() == 0);
  assert(!runtime.start());
  assert(handled == (stage == "terminal" || committed ? 1U : 0U));
  if (arm == "l3" && stage != "selection") assert(counts.mts_eq_temporal_uses > 0);
}
