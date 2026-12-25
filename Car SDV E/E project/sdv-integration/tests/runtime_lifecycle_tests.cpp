#include "sdv/runtime.hpp"

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <variant>
#include <vector>

#if defined(__linux__)
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using zonalsdv::common::Accounting;
using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TerminalReason;
using zonalsdv::common::TerminalStatus;
using zonalsdv::common::account_terminal_outcomes;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::ReleaseAwareOptions;
using zonalsdv::sdv::ReleaseForecast;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::VehicleServiceFramework;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_runtime_restarts_after_a_graceful_stop() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  check(runtime.register_service("control", [](const auto&) {}),
        "service registers before first start");
  check(runtime.start(), "runtime starts the first lifecycle");
  const RuntimeRequest request{
      JobRelease{JobId{"control", 0, "run-restart"}, 100,
                 std::numeric_limits<std::uint64_t>::max(), std::nullopt},
      100,
      0};
  check(runtime.dispatch("control", request) == DispatchResult::Accepted,
        "first lifecycle accepts a new job identity");
  check(runtime.wait_idle(std::chrono::seconds{2}),
        "first lifecycle reaches its terminal state");
  runtime.stop();
  check(runtime.start(), "runtime starts again after a graceful stop");
  check(runtime.dispatch("control", request) == DispatchResult::DuplicateJob,
        "job identity remains unique across a runtime restart");
  runtime.stop();
  check(runtime.terminal_outcomes().size() == 1,
        "restart duplicate does not add a second terminal outcome");
}

void test_runtime_rejects_a_duplicate_job_identity() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  const auto registered = runtime.register_service("control", [](const auto&) {});
  const auto started = runtime.start();
  check(registered && started, "runtime starts for duplicate identity test");
  if (!registered || !started) return;

  const RuntimeRequest original{
      JobRelease{JobId{"control", 0, "run-1"}, 100, 1'000'000, std::nullopt},
      100,
      0};
  check(runtime.dispatch("control", original) == DispatchResult::Accepted,
        "first occurrence of a job identity is accepted");
  check(runtime.wait_idle(std::chrono::seconds{2}),
        "first occurrence reaches a terminal state");
  check(runtime.dispatch("control", original) == DispatchResult::DuplicateJob,
        "duplicate run/task/sequence identity is rejected after completion");
  check(runtime.terminal_outcomes().size() == 1,
        "duplicate identity does not create a second terminal outcome");
  runtime.stop();
}

void test_runtime_rejects_future_actual_release_timestamp() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  const auto registered = runtime.register_service("control", [](const auto&) {});
  const auto started = runtime.start();
  check(registered && started, "runtime starts for future timestamp validation");
  if (!registered || !started) return;

  const RuntimeRequest future_release{
      JobRelease{JobId{"control", 0, "run-future"}, 100,
                 std::numeric_limits<std::uint64_t>::max(), std::nullopt},
      std::numeric_limits<std::uint64_t>::max(),
      0};
  check(runtime.dispatch("control", future_release) == DispatchResult::InvalidRequest,
        "actual release timestamp after current monotonic time is rejected");
  check(runtime.counts().released == 0 && runtime.terminal_outcomes().empty(),
        "invalid future timestamp is not admitted or counted as a release");
  runtime.stop();
}

void test_success_has_one_accounted_completion_timestamp() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  const auto registered = runtime.register_service("control", [](const auto&) {});
  const auto started = runtime.start();
  check(registered && started, "runtime starts for terminal outcome test");
  if (!registered || !started) return;

  const JobRelease release{
      JobId{"control", 0, "run-1"}, 100,
      std::numeric_limits<std::uint64_t>::max(), std::nullopt};
  check(runtime.dispatch("control", RuntimeRequest{release, 100, 0}) ==
            DispatchResult::Accepted,
        "valid job is accepted for terminal outcome test");
  check(runtime.wait_idle(std::chrono::seconds{2}), "valid job reaches completion");
  runtime.stop();

  const auto outcomes = runtime.terminal_outcomes();
  const auto accounting_result =
      account_terminal_outcomes(std::vector<JobRelease>{release}, outcomes);
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr && accounting->completed_on_time == 1 &&
            accounting->deadline_miss_count == 0,
        "runtime terminal outcome satisfies CP-02 accounting");
  check(outcomes.size() == 1 && outcomes.front().work_completion_ns.has_value() &&
            outcomes.front().result_delivery_ns == outcomes.front().work_completion_ns &&
            outcomes.front().terminal_ns == *outcomes.front().result_delivery_ns,
        "runtime and result delivery share one canonical completion timestamp");
}

void test_handler_failure_has_a_dropped_terminal_outcome() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  const auto registered = runtime.register_service(
      "control", [](const auto&) { throw std::runtime_error("handler failed"); });
  const auto started = runtime.start();
  check(registered && started, "runtime starts for handler failure test");
  if (!registered || !started) return;

  const JobRelease release{
      JobId{"control", 0, "run-1"}, 100,
      std::numeric_limits<std::uint64_t>::max(), std::nullopt};
  check(runtime.dispatch("control", RuntimeRequest{release, 100, 0}) ==
            DispatchResult::Accepted,
        "job reaches handler failure path");
  check(runtime.wait_idle(std::chrono::seconds{2}), "failed job reaches terminal state");
  runtime.stop();

  const auto outcomes = runtime.terminal_outcomes();
  const auto accounting_result =
      account_terminal_outcomes(std::vector<JobRelease>{release}, outcomes);
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr && accounting->dropped == 1 &&
            accounting->deadline_miss_count == 1,
        "handler failure is conserved as one dropped deadline miss");
  check(outcomes.size() == 1 && outcomes.front().status == TerminalStatus::Dropped &&
            outcomes.front().reason == TerminalReason::HandlerFailed,
        "handler failure carries its explicit terminal reason");
}

void test_queue_full_release_has_one_dropped_terminal_outcome() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool handler_started = false;
  bool release_handler = false;
  const auto release = [](const std::uint64_t sequence) {
    return JobRelease{JobId{"control", sequence, "run-1"}, 100,
                      std::numeric_limits<std::uint64_t>::max(), std::nullopt};
  };
  check(runtime.register_service("control", [&](const RuntimeRequest& request) {
          if (request.release.id.sequence != 0) return;
          std::unique_lock lock(gate_mutex);
          handler_started = true;
          gate_changed.notify_all();
          gate_changed.wait(lock, [&] { return release_handler; });
        }) && runtime.start(),
        "single-worker queue-full runtime starts");
  check(runtime.dispatch("control", RuntimeRequest{release(0), 100, 0}) ==
            DispatchResult::Accepted,
        "blocking request is accepted");
  {
    std::unique_lock lock(gate_mutex);
    check(gate_changed.wait_for(lock, std::chrono::seconds{2},
                                [&] { return handler_started; }),
          "blocking request occupies the worker");
  }
  check(runtime.dispatch("control", RuntimeRequest{release(1), 100, 0}) ==
            DispatchResult::Accepted,
        "one request fits in the pending queue");
  check(runtime.dispatch("control", RuntimeRequest{release(2), 100, 0}) ==
            DispatchResult::QueueFull,
        "request beyond queue capacity is dropped");
  {
    std::lock_guard lock(gate_mutex);
    release_handler = true;
  }
  gate_changed.notify_all();
  check(runtime.wait_idle(std::chrono::seconds{2}), "queued requests drain");
  runtime.stop();

  const std::vector<JobRelease> releases{release(0), release(1), release(2)};
  const auto accounting_result =
      account_terminal_outcomes(releases, runtime.terminal_outcomes());
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr && accounting->released == 3 &&
            accounting->completed_on_time == 2 && accounting->dropped == 1 &&
            accounting->deadline_miss_count == 1,
        "queue-full terminal is conserved once with one deadline miss");
}

void test_prework_ttl_expiry_has_one_expired_terminal_outcome() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  const auto registered = runtime.register_service("control", [](const auto&) {});
  const auto started = runtime.start();
  check(registered && started, "runtime starts for pre-work TTL test");
  if (!registered || !started) return;

  const JobRelease release{
      JobId{"control", 0, "run-ttl"}, 100, 1000, 101};
  check(runtime.dispatch("control", RuntimeRequest{release, 101, 0}) ==
            DispatchResult::Expired,
        "request released at TTL expiry is rejected before work");
  runtime.stop();

  const auto outcomes = runtime.terminal_outcomes();
  const auto accounting_result =
      account_terminal_outcomes(std::vector<JobRelease>{release}, outcomes);
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr && accounting->expired == 1 &&
            accounting->deadline_miss_count == 1,
        "TTL expiry is conserved once as an expired deadline miss");
  check(outcomes.size() == 1 && outcomes.front().status == TerminalStatus::Expired &&
            outcomes.front().reason == TerminalReason::TtlExpiredBeforeWork &&
            !outcomes.front().work_completion_ns.has_value() &&
            !outcomes.front().result_delivery_ns.has_value(),
        "pre-work expiry records no work completion or delivery");
}

RuntimeOptions release_aware_options() {
  RuntimeOptions options;
  options.policy = SchedulingPolicy::ReleaseAwareEdf;
  options.release_aware = ReleaseAwareOptions{100, 0, 0, 100};
  return options;
}

ReleaseForecast release_forecast() {
  return ReleaseForecast{100, 1'000, 10, 0,
                         JobId{"control", 0, "run-paused"}};
}

void test_paused_runtime_rejects_dispatch_until_release() {
  VehicleServiceFramework runtime(RuntimeOptions{});
  check(runtime.register_service("control", [](const auto&) {}) &&
            runtime.start_paused(),
        "paused runtime reaches its readiness barrier");
  const RuntimeRequest request{
      JobRelease{JobId{"control", 0, "run-paused"}, 100,
                 std::numeric_limits<std::uint64_t>::max(), std::nullopt},
      100,
      0};
  check(runtime.dispatch("control", request) == DispatchResult::NotRunning,
        "paused runtime rejects admission before worker release");
  check(runtime.release_workers(), "configured ordinary runtime releases workers");
  runtime.stop();
}

void test_release_aware_paused_runtime_requires_forecasts() {
  VehicleServiceFramework runtime(release_aware_options());
  check(runtime.register_service("control", [](const auto&) {}) &&
            runtime.start_paused(),
        "release-aware runtime reaches its readiness barrier");
  check(!runtime.release_workers(),
        "release-aware runtime cannot release without forecasts");
  check(runtime.configure_release_forecasts({release_forecast()}) &&
            runtime.release_workers(),
        "release-aware runtime releases after forecast installation");
  runtime.stop();
}

void test_forecasts_cannot_be_configured_after_unpaused_start() {
  VehicleServiceFramework runtime(release_aware_options());
  check(runtime.register_service("control", [](const auto&) {}) && runtime.start(),
        "release-aware legacy start remains available");
  check(!runtime.configure_release_forecasts({release_forecast()}),
        "forecast configuration is rejected after workers are unpaused");
  runtime.stop();
}

}

int main() {
  test_runtime_restarts_after_a_graceful_stop();
  test_runtime_rejects_a_duplicate_job_identity();
  test_runtime_rejects_future_actual_release_timestamp();
  test_success_has_one_accounted_completion_timestamp();
  test_handler_failure_has_a_dropped_terminal_outcome();
  test_queue_full_release_has_one_dropped_terminal_outcome();
  test_prework_ttl_expiry_has_one_expired_terminal_outcome();
  test_paused_runtime_rejects_dispatch_until_release();
  test_release_aware_paused_runtime_requires_forecasts();
  test_forecasts_cannot_be_configured_after_unpaused_start();
  return failures == 0 ? 0 : 1;
}
