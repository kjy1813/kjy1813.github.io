#include "sdv/runtime.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::sdv::BatchDispatchItem;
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

RuntimeRequest request(const std::uint64_t sequence,
                       const std::uint64_t release_ns,
                       const std::uint64_t deadline_ns,
                       const std::uint64_t cost_ns,
                       const std::uint64_t forecast_index,
                       const std::optional<std::uint64_t> ttl = std::nullopt) {
  return RuntimeRequest{
      JobRelease{JobId{"control", sequence, "release-worker"}, release_ns,
                 deadline_ns, ttl},
      monotonic_now_ns(), 0, cost_ns, forecast_index};
}

ReleaseForecast forecast(const std::uint64_t sequence,
                         const std::uint64_t release_ns,
                         const std::uint64_t deadline_ns,
                         const std::uint64_t cost_ns,
                         const std::uint64_t forecast_index) {
  return ReleaseForecast{release_ns, deadline_ns, cost_ns, forecast_index,
                         JobId{"control", sequence, "release-worker"}};
}

RuntimeOptions release_options(std::vector<ReleaseForecast> forecasts) {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 4;
  options.policy = SchedulingPolicy::ReleaseAwareCostSlack;
  options.release_aware = ReleaseAwareOptions{2'000'000'000ULL,
                                               1'000'000'000ULL,
                                               0, 2'000'000'000ULL};
  options.release_forecasts = std::move(forecasts);
  return options;
}

std::vector<std::uint64_t> observed_order(const bool positive) {
  const auto origin = monotonic_now_ns();
  const auto c_release = origin + 10'000'000;
  const auto c_deadline = origin + (positive ? 15'000'000 : 50'000'000);
  auto options = release_options({
      forecast(0, origin, origin + 100'000'000, 1'000'000, 0),
      forecast(1, origin, origin + 40'000'000, 15'000'000, 1),
      forecast(2, c_release, c_deadline, 2'000'000, 2),
  });
  options.release_aware->release_jitter_ns = 5'000'000;
  VehicleServiceFramework runtime(options);
  std::mutex order_mutex;
  std::vector<std::uint64_t> order;
  const auto handler = [&](const RuntimeRequest& item) {
    {
      std::lock_guard lock(order_mutex);
      order.push_back(item.release.id.sequence);
    }
    if (item.release.id.sequence == 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    } else if (item.release.id.sequence == 1) {
      std::this_thread::sleep_for(std::chrono::milliseconds{15});
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
  };
  if (!runtime.register_service("control", handler) || !runtime.start()) return {};
  const auto first = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, origin + 100'000'000, 1'000'000, 0)},
      {"control", request(1, origin, origin + 40'000'000, 15'000'000, 1)},
  });
  std::this_thread::sleep_until(std::chrono::steady_clock::time_point{
      std::chrono::nanoseconds{c_release}});
  const auto third = runtime.dispatch_same_release_batch({
      {"control", request(2, c_release, c_deadline, 2'000'000, 2)},
  });
  const auto drained = runtime.wait_idle(std::chrono::seconds{2});
  runtime.stop();
  if (first != std::vector<DispatchResult>(2, DispatchResult::Accepted) ||
      third != std::vector<DispatchResult>(1, DispatchResult::Accepted) ||
      !drained) {
    return {};
  }
  return order;
}

void test_actual_worker_start_order() {
  check(observed_order(true) == std::vector<std::uint64_t>{0, 2, 1},
        "positive fixture starts workers in A,C,B order");
  check(observed_order(false) == std::vector<std::uint64_t>{1, 2, 0},
        "negative fixture keeps B,C,A worker start order");
}

void test_single_dispatch_is_rejected_for_release_aware_runtime() {
  const auto origin = monotonic_now_ns();
  VehicleServiceFramework runtime(release_options(
      {forecast(0, origin, origin + 1'000'000'000, 1, 0)}));
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "batch-only release-aware fixture starts");
  check(runtime.dispatch("control", request(0, origin,
                                               origin + 1'000'000'000, 1, 0)) ==
            DispatchResult::InvalidRequest,
        "release-aware runtime rejects single-item dispatch at its API boundary");
  runtime.stop();
}

void test_observed_forecast_does_not_reappear_after_completion() {
  const auto origin = monotonic_now_ns();
  auto options = release_options({
      forecast(0, origin, origin + 50'000'000, 40'000'000, 0),
      forecast(1, origin, origin + 500'000'000, 100'000'000, 1),
  });
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "forecast completion lifecycle fixture starts");
  const auto results = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, origin + 50'000'000, 40'000'000, 0)},
      {"control", request(1, origin, origin + 500'000'000, 100'000'000, 1)},
  });
  check(results == std::vector<DispatchResult>(2, DispatchResult::Accepted) &&
            runtime.wait_idle(std::chrono::milliseconds{200}),
        "dequeued forecast remains observed and cannot defer the next job");
  runtime.stop();
}

void test_terminal_admission_failure_marks_forecast_observed() {
  const auto origin = monotonic_now_ns();
  auto options = release_options({
      forecast(0, origin, origin + 50'000'000, 40'000'000, 0),
      forecast(1, origin, origin + 500'000'000, 100'000'000, 1),
  });
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "terminal admission lifecycle fixture starts");
  const auto results = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, origin + 50'000'000, 40'000'000, 0,
                          origin + 1)},
      {"control", request(1, origin, origin + 500'000'000, 100'000'000, 1)},
  });
  check(results.size() == 2 && results[0] == DispatchResult::Expired &&
            results[1] == DispatchResult::Accepted &&
            runtime.wait_idle(std::chrono::milliseconds{200}),
        "terminal admission failure cannot remain an unseen forecast threat");
  runtime.stop();
}

void test_stop_bypasses_anticipatory_wait() {
  const auto origin = monotonic_now_ns();
  auto options = release_options({
      forecast(0, origin, origin + 5'000'000'000ULL, 1'000'000'000ULL, 0),
      forecast(1, origin + 1'000'000'000ULL,
               origin + 1'100'000'000ULL, 100'000'000, 1),
  });
  options.tracing_enabled = true;
  options.trace_capacity = 16;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "stop-wait fixture starts");
  const auto result = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, origin + 5'000'000'000ULL,
                          1'000'000'000ULL, 0)},
  });
  std::this_thread::sleep_for(std::chrono::milliseconds{20});
  const auto before = std::chrono::steady_clock::now();
  runtime.stop();
  const auto elapsed = std::chrono::steady_clock::now() - before;
  check(result == std::vector<DispatchResult>(1, DispatchResult::Accepted) &&
             elapsed < std::chrono::milliseconds{200},
         "stop bypasses release anticipation and drains promptly");
  bool stopping_wake = false;
  for (const auto& event : runtime.dispatch_telemetry_snapshot()) {
    if (event.outcome == zonalsdv::sdv::DispatchTelemetryOutcome::Wait &&
        event.wake_reason == zonalsdv::sdv::DispatchWakeReason::Stopping &&
        event.requested_wake_ns && event.actual_resume_ns) {
      stopping_wake = true;
    }
  }
  check(stopping_wake,
        "stop-interrupted wait records requested wake, actual resume, and reason");
}

void test_ttl_boundary_wakes_anticipatory_wait() {
  const auto origin = monotonic_now_ns();
  const auto ttl = origin + 30'000'000;
  auto options = release_options({
      forecast(0, origin, origin + 5'000'000'000ULL, 1'000'000'000ULL, 0),
      forecast(1, origin + 1'000'000'000ULL,
               origin + 1'100'000'000ULL, 100'000'000, 1),
  });
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "TTL wake fixture starts");
  const auto result = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, origin + 5'000'000'000ULL,
                          1'000'000'000ULL, 0, ttl)},
  });
  check(result == std::vector<DispatchResult>(1, DispatchResult::Accepted) &&
            runtime.wait_idle(std::chrono::milliseconds{200}) &&
            runtime.counts().expired_before_work == 1,
        "anticipatory wait wakes at TTL and expires using the current clock");
  runtime.stop();
}

void test_forecast_index_cannot_be_swapped_between_identical_jobs() {
  const auto origin = monotonic_now_ns();
  const auto deadline = origin + 1'000'000'000;
  auto options = release_options({
      {origin, deadline, 1, 0,
       JobId{"control", 0, "release-worker"}},
      {origin, deadline, 1, 1,
       JobId{"control", 1, "release-worker"}},
  });
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "forecast identity fixture starts");
  const auto results = runtime.dispatch_same_release_batch({
      {"control", request(0, origin, deadline, 1, 1)},
      {"control", request(1, origin, deadline, 1, 0)},
  });
  check(results ==
            std::vector<DispatchResult>(2, DispatchResult::InvalidRequest) &&
            runtime.counts().released == 0,
        "forecast indexes cannot be swapped between timing-identical jobs");
  runtime.stop();
}

void test_fixed_guard_accepts_zero_cost_forecasts_and_requests() {
  const auto origin = monotonic_now_ns();
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.policy = SchedulingPolicy::FixedLookaheadGuard;
  options.release_aware =
      ReleaseAwareOptions{1'000'000, 100'000, 10'000, 500'000};
  options.release_forecasts = {
      {origin, origin + 1'000'000, 0, 0,
       JobId{"control", 0, "release-worker"}}};
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "fixed guard starts without configured execution-cost estimates");
  check(runtime.dispatch_same_release_batch({
            {"control", request(0, origin, origin + 1'000'000, 42, 0)},
        }) == std::vector<DispatchResult>{DispatchResult::Accepted} &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "fixed guard admission does not consult a request cost estimate");
  runtime.stop();
  bool bounded_decision = false;
  const auto trace = runtime.trace_snapshot();
  for (const auto& event : trace) {
    if (event.stage == zonalsdv::sdv::TraceStage::Dequeued &&
        event.decision_started_ns.has_value() &&
        event.decision_completed_ns.has_value()) {
      bounded_decision =
          *event.decision_completed_ns >= *event.decision_started_ns;
    }
  }
  check(bounded_decision,
        "fixed guard dequeue trace carries valid decision timing bounds");
}

}

int main() {
  test_actual_worker_start_order();
  test_single_dispatch_is_rejected_for_release_aware_runtime();
  test_observed_forecast_does_not_reappear_after_completion();
  test_terminal_admission_failure_marks_forecast_observed();
  test_stop_bypasses_anticipatory_wait();
  test_ttl_boundary_wakes_anticipatory_wait();
  test_forecast_index_cannot_be_swapped_between_identical_jobs();
  test_fixed_guard_accepts_zero_cost_forecasts_and_requests();
  return failures == 0 ? 0 : 1;
}
