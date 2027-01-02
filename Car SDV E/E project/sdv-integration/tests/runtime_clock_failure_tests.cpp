#include "sdv/runtime.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::ReleaseAwareOptions;
using zonalsdv::sdv::ReleaseForecast;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::monotonic_now_ns;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

RuntimeRequest request(const std::uint64_t origin) {
  return RuntimeRequest{
      JobRelease{JobId{"control", 0, "clock-failure"}, origin,
                 origin + 1'000'000'000, std::nullopt},
      monotonic_now_ns(), 0, 1'000'000, 0};
}

RuntimeOptions options(const std::uint64_t origin) {
  RuntimeOptions value;
  value.worker_count = 1;
  value.queue_capacity = 1;
  value.policy = SchedulingPolicy::ReleaseAwareCostSlack;
  value.release_aware = ReleaseAwareOptions{2'000'000'000ULL,
                                             1'000'000'000ULL,
                                             0, 2'000'000'000ULL};
  value.release_forecasts = {
      ReleaseForecast{origin, origin + 1'000'000'000, 1'000'000, 0,
                      JobId{"control", 0, "clock-failure"}}};
  return value;
}

void test_clock_failure_invalidates_accepted_work_and_stops() {
  const auto origin = monotonic_now_ns();
  auto runtime_options = options(origin);
  std::atomic<std::size_t> clock_calls{0};
  runtime_options.monotonic_clock = [&] {
    return clock_calls.fetch_add(1) == 0 ? monotonic_now_ns() : 0;
  };
  VehicleServiceFramework runtime(std::move(runtime_options));
  std::atomic<std::size_t> handler_calls{0};
  check(runtime.register_service("control", [&](const RuntimeRequest&) {
          handler_calls.fetch_add(1);
        }) && runtime.start(),
        "clock-failure fixture starts");
  auto item = request(origin);
  item.actual_release_ns = origin;
  const auto result = runtime.dispatch_same_release_batch(
      {{"control", std::move(item)}});
  const auto idle = runtime.wait_idle(std::chrono::milliseconds{200});
  const auto before_stop = std::chrono::steady_clock::now();
  runtime.stop();
  const auto stop_elapsed = std::chrono::steady_clock::now() - before_stop;
  const auto counts = runtime.counts();
  check(result == std::vector<DispatchResult>(1, DispatchResult::Accepted) &&
            !idle && stop_elapsed < std::chrono::milliseconds{200} &&
            counts.clock_failed && counts.released == 1 &&
            counts.unfinished_after_drain == 1 &&
            counts.deadline_miss_count == 1 && handler_calls.load() == 0 &&
            runtime.terminal_outcomes().empty(),
        "clock failure invalidates accepted work without fake terminal time");
}

void test_completion_clock_failure_is_not_handler_failure() {
  const auto origin = monotonic_now_ns();
  auto runtime_options = options(origin);
  std::atomic<std::size_t> clock_calls{0};
  runtime_options.monotonic_clock = [&] {
    return clock_calls.fetch_add(1) < 5 ? monotonic_now_ns() : 0;
  };
  VehicleServiceFramework runtime(std::move(runtime_options));
  std::atomic<std::size_t> handler_calls{0};
  check(runtime.register_service("control", [&](const RuntimeRequest&) {
          handler_calls.fetch_add(1);
        }) && runtime.start(),
        "completion-clock-failure fixture starts");
  auto item = request(origin);
  item.actual_release_ns = origin;
  const auto result = runtime.dispatch_same_release_batch(
      {{"control", std::move(item)}});
  const auto idle = runtime.wait_idle(std::chrono::milliseconds{200});
  runtime.stop();
  const auto counts = runtime.counts();
  check(result == std::vector<DispatchResult>(1, DispatchResult::Accepted) &&
            !idle && counts.clock_failed && counts.released == 1 &&
            counts.unfinished_after_drain == 1 &&
            counts.deadline_miss_count == 1 &&
            counts.handler_failures == 0 && counts.dropped == 0 &&
            handler_calls.load() == 1 && runtime.terminal_outcomes().empty(),
        "completion clock failure has no handler classification or timestamp");
}

void test_post_selection_clock_failure_retains_only_true_decision_bounds() {
  const auto origin = monotonic_now_ns();
  auto runtime_options = options(origin);
  std::atomic<std::size_t> clock_calls{0};
  std::mutex idle_mutex;
  std::condition_variable idle_changed;
  bool idle_sampled = false;
  runtime_options.tracing_enabled = true;
  runtime_options.trace_capacity = 8;
  runtime_options.monotonic_clock = [&] {
    switch (clock_calls.fetch_add(1)) {
      case 0: {
        std::lock_guard lock(idle_mutex);
        idle_sampled = true;
        idle_changed.notify_one();
        return origin;
      }
      case 1: return origin;
      case 2: return origin;
      case 3: return origin + 10;
      case 4: return origin + 20;
      default: return std::uint64_t{0};
    }
  };
  VehicleServiceFramework runtime(std::move(runtime_options));
  std::atomic<std::size_t> handler_calls{0};
  check(runtime.register_service("control", [&](const RuntimeRequest&) {
          handler_calls.fetch_add(1);
        }) && runtime.start(),
        "post-selection clock-failure fixture starts");
  {
    std::unique_lock lock(idle_mutex);
    if (!idle_changed.wait_for(lock, std::chrono::seconds{1}, [&] { return idle_sampled; })) {
      check(false, "post-selection worker reaches idle clock sample");
      lock.unlock();
      runtime.stop();
      return;
    }
  }
  auto item = request(origin);
  item.actual_release_ns = origin;
  const auto result = runtime.dispatch_same_release_batch(
      {{"control", std::move(item)}});
  check(result == std::vector<DispatchResult>{DispatchResult::Accepted} &&
            !runtime.wait_idle(std::chrono::milliseconds{200}),
        "post-selection clock failure invalidates the run");
  runtime.stop();
  const auto all_events = runtime.dispatch_telemetry_snapshot();
  std::vector<zonalsdv::sdv::DispatchTelemetryEvent> events;
  for (const auto& event : all_events) {
    if (event.outcome == zonalsdv::sdv::DispatchTelemetryOutcome::Selected) events.push_back(event);
  }
  const auto counts = runtime.counts();
  check(all_events.size() == 2 && events.size() == 1 &&
            events.front().decision_started_ns == origin + 10 &&
            events.front().decision_completed_ns == origin + 20 &&
            counts.dispatch_clock_unavailable == 1 && counts.clock_failed &&
            counts.unfinished_after_drain == 1 && handler_calls.load() == 0 &&
            runtime.terminal_outcomes().empty(),
        "post-selection clock failure emits no fake dequeue/start/terminal time");
}

}

int main() {
  test_clock_failure_invalidates_accepted_work_and_stops();
  test_completion_clock_failure_is_not_handler_failure();
  test_post_selection_clock_failure_retains_only_true_decision_bounds();
  return failures == 0 ? 0 : 1;
}
