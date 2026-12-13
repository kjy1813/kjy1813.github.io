#include "sdv/runtime.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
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
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::ServiceHandler;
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

RuntimeRequest request(const std::uint64_t sequence, const std::int32_t priority,
                       const std::uint64_t deadline_ns = 1'000'000'000) {
  return {JobRelease{JobId{"control", sequence, "run-1"}, 100, deadline_ns,
                     std::nullopt},
          100, priority};
}

std::uint64_t runtime_clock_now_ns() {
  const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

void test_lifecycle_and_bounded_queue() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 2;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool first_started = false;
  bool release_first = false;
  const ServiceHandler handler = [&](const RuntimeRequest& item) {
    if (item.release.id.sequence != 0) return;
    std::unique_lock lock(gate_mutex);
    first_started = true;
    gate_changed.notify_all();
    gate_changed.wait(lock, [&] { return release_first; });
  };

  check(!runtime.register_service("", handler), "empty service identifier rejected");
  check(runtime.register_service("control", handler), "service registers before start");
  check(!runtime.register_service("control", handler), "duplicate service registration rejected");
  check(runtime.dispatch("control", request(0, 1)) == DispatchResult::NotRunning,
        "dispatch before start rejected");
  check(runtime.start(), "worker runtime starts with bounded options");
  check(!runtime.start(), "runtime cannot be started twice");
  check(runtime.dispatch("unknown", request(1, 1)) == DispatchResult::UnknownService,
        "unknown service dispatch rejected");
  check(runtime.dispatch("control", request(0, 1)) == DispatchResult::Accepted,
        "first request accepted");
  {
    std::unique_lock lock(gate_mutex);
    const auto started = gate_changed.wait_for(lock, std::chrono::seconds(2),
                                               [&] { return first_started; });
    check(started, "worker begins first request");
  }
  check(runtime.dispatch("control", request(1, 1)) == DispatchResult::Accepted,
        "one queued request fits the configured capacity");
  check(runtime.dispatch("control", request(2, 1)) == DispatchResult::QueueFull,
        "request beyond queue capacity is rejected");
  check(runtime.queue_depth() == 1, "pending queue never exceeds its capacity");
  {
    std::lock_guard lock(gate_mutex);
    release_first = true;
  }
  gate_changed.notify_all();
  check(runtime.wait_idle(std::chrono::seconds(2)), "accepted requests drain");
  runtime.stop();
  const auto counts = runtime.counts();
  check(counts.queue_full == 1, "queue-full drop is counted once");
  check(counts.completed_on_time + counts.late == 2,
        "both accepted requests receive a terminal completion classification");
  check(counts.deadline_miss_count == counts.late + counts.queue_full,
        "deadline misses are counted separately from terminal classes");
  check(runtime.trace_snapshot().size() == options.trace_capacity &&
            counts.trace_dropped > 0,
        "trace buffer stays bounded and counts trace loss");
}

void test_ttl_before_and_after_work() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 2;
  VehicleServiceFramework queued_runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool blocker_started = false;
  bool release_blocker = false;
  const ServiceHandler blocking_handler = [&](const RuntimeRequest& item) {
    if (item.release.id.sequence != 0) return;
    std::unique_lock lock(gate_mutex);
    blocker_started = true;
    gate_changed.notify_all();
    gate_changed.wait(lock, [&] { return release_blocker; });
  };
  check(queued_runtime.register_service("queue", blocking_handler) &&
            queued_runtime.start(),
        "TTL queue test runtime starts");
  check(queued_runtime.dispatch("queue", request(0, 0)) == DispatchResult::Accepted,
        "blocking request accepted before queued TTL case");
  {
    std::unique_lock lock(gate_mutex);
    check(gate_changed.wait_for(lock, std::chrono::seconds(2),
                                [&] { return blocker_started; }),
          "blocking request occupies the only worker");
  }
  const auto queued_release_ns = runtime_clock_now_ns();
  const RuntimeRequest queued_ttl_request{
      JobRelease{JobId{"control", 1, "run-1"}, queued_release_ns,
                 queued_release_ns + 1'000'000'000,
                 queued_release_ns + 10'000'000},
      queued_release_ns, 0};
  check(queued_runtime.dispatch("queue", queued_ttl_request) ==
            DispatchResult::Accepted,
        "fresh request enters bounded queue before TTL expires");
  std::this_thread::sleep_for(std::chrono::milliseconds(15));
  {
    std::lock_guard lock(gate_mutex);
    release_blocker = true;
  }
  gate_changed.notify_all();
  check(queued_runtime.wait_idle(std::chrono::seconds(2)),
        "queued TTL request reaches a terminal decision");
  queued_runtime.stop();
  check(queued_runtime.counts().expired_before_work == 1,
        "TTL expiry while queued prevents work dispatch");

  VehicleServiceFramework in_flight_runtime(options);
  const ServiceHandler slow_handler = [](const RuntimeRequest&) {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  };
  check(in_flight_runtime.register_service("slow", slow_handler) &&
            in_flight_runtime.start(),
        "in-flight TTL test runtime starts");
  const auto running_release_ns = runtime_clock_now_ns();
  const RuntimeRequest running_ttl_request{
      JobRelease{JobId{"control", 2, "run-1"}, running_release_ns,
                 running_release_ns + 1'000'000'000,
                 running_release_ns + 5'000'000},
      running_release_ns, 0};
  check(in_flight_runtime.dispatch("slow", running_ttl_request) ==
            DispatchResult::Accepted,
        "in-flight request accepted before TTL expires");
  check(in_flight_runtime.wait_idle(std::chrono::seconds(2)),
        "in-flight TTL request completes");
  in_flight_runtime.stop();
  check(in_flight_runtime.counts().expired_after_work == 1 &&
            in_flight_runtime.counts().deadline_miss_count == 1,
        "uncancelled work completing after TTL is expired and a deadline miss");
}

std::vector<std::uint64_t> scheduled_order(const SchedulingPolicy policy) {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 4;
  options.policy = policy;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool first_started = false;
  bool release_first = false;
  std::mutex order_mutex;
  std::vector<std::uint64_t> order;
  const ServiceHandler handler = [&](const RuntimeRequest& item) {
    if (item.release.id.sequence == 0) {
      std::unique_lock lock(gate_mutex);
      first_started = true;
      gate_changed.notify_all();
      gate_changed.wait(lock, [&] { return release_first; });
      return;
    }
    std::lock_guard lock(order_mutex);
    order.push_back(item.release.id.sequence);
  };
  if (!runtime.register_service("control", handler) || !runtime.start()) return {};
  if (runtime.dispatch("control", request(0, 0, 10'000)) != DispatchResult::Accepted) {
    runtime.stop();
    return {};
  }
  {
    std::unique_lock lock(gate_mutex);
    if (!gate_changed.wait_for(lock, std::chrono::seconds(2),
                               [&] { return first_started; })) {
      release_first = true;
      lock.unlock();
      gate_changed.notify_all();
      runtime.stop();
      return {};
    }
  }
  const auto accepted =
      runtime.dispatch("control", request(1, 1, 400)) == DispatchResult::Accepted &&
      runtime.dispatch("control", request(2, 3, 300)) == DispatchResult::Accepted &&
      runtime.dispatch("control", request(3, 2, 200)) == DispatchResult::Accepted;
  {
    std::lock_guard lock(gate_mutex);
    release_first = true;
  }
  gate_changed.notify_all();
  const auto drained = runtime.wait_idle(std::chrono::seconds(2));
  runtime.stop();
  if (!accepted || !drained) return {};
  return order;
}

void test_fifo_priority_and_edf_baselines() {
  const std::vector<std::uint64_t> fifo_expected{1, 2, 3};
  const std::vector<std::uint64_t> priority_expected{2, 3, 1};
  const std::vector<std::uint64_t> edf_expected{3, 2, 1};
  check(scheduled_order(SchedulingPolicy::Fifo) == fifo_expected,
        "FIFO baseline preserves queue order");
  check(scheduled_order(SchedulingPolicy::StaticPriority) == priority_expected,
        "static-priority baseline schedules higher priority first");
  check(scheduled_order(SchedulingPolicy::EarliestDeadlineFirst) == edf_expected,
        "EDF baseline schedules earliest absolute deadline first");
}

void test_multiworker_service_dispatch() {
  RuntimeOptions options;
  options.worker_count = 2;
  options.queue_capacity = 8;
  VehicleServiceFramework runtime(options);
  std::atomic<std::size_t> active{0};
  std::atomic<std::size_t> maximum_active{0};
  const ServiceHandler handler = [&](const RuntimeRequest&) {
    const auto current = active.fetch_add(1) + 1;
    auto maximum = maximum_active.load();
    while (current > maximum && !maximum_active.compare_exchange_weak(maximum, current)) {
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    active.fetch_sub(1);
  };
  check(runtime.register_service("body", handler) && runtime.start(),
        "two-worker virtual ECU starts a registered service");
  bool all_accepted = true;
  for (std::uint64_t sequence = 0; sequence < 8; ++sequence) {
    all_accepted = all_accepted &&
                   runtime.dispatch("body", request(sequence, 0)) ==
                       DispatchResult::Accepted;
  }
  check(all_accepted, "bounded multi-worker queue accepts offered requests");
  check(runtime.wait_idle(std::chrono::seconds(3)), "multi-worker queue drains");
  runtime.stop();
  check(maximum_active.load() >= 2, "virtual ECU executes work on multiple workers");
  check(runtime.counts().completed_on_time + runtime.counts().late == 8,
        "each accepted worker request is classified once");
}

void test_runtime_configuration_bounds() {
  RuntimeOptions options;
  options.worker_count = 0;
  VehicleServiceFramework no_workers(options);
  check(!no_workers.start(), "zero-worker runtime configuration rejected");

  options.worker_count = 1;
  options.queue_capacity = zonalsdv::sdv::max_queue_capacity + 1;
  VehicleServiceFramework oversized_queue(options);
  check(!oversized_queue.start(), "queue capacity above the configured bound rejected");

  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = zonalsdv::sdv::max_trace_capacity + 1;
  VehicleServiceFramework oversized_trace(options);
  check(!oversized_trace.start(), "trace capacity above the configured bound rejected");
}

void test_trace_toggle_and_deterministic_cpu_work() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 4;
  options.tracing_enabled = true;
  options.trace_capacity = 32;
  VehicleServiceFramework traced(options);
  std::atomic<std::uint64_t> checksum{0};
  const ServiceHandler handler = [&](const RuntimeRequest& item) {
    checksum.fetch_xor(zonalsdv::sdv::deterministic_cpu_work(1000,
                                                             item.release.id.sequence + 1));
  };
  check(traced.register_service("compute", handler) && traced.start(),
        "traced service runtime starts");
  for (std::uint64_t sequence = 0; sequence < 4; ++sequence) {
    check(traced.dispatch("compute", request(sequence, 0)) == DispatchResult::Accepted,
          "traced workload request accepted");
  }
  check(traced.wait_idle(std::chrono::seconds(2)), "traced workload drains");
  traced.stop();
  check(traced.trace_snapshot().size() == 12,
        "tracing records enqueue/start/completion events");
  check(checksum.load() != 0, "CPU work result is consumed by the service");
  check(zonalsdv::sdv::deterministic_cpu_work(100, 7) ==
            zonalsdv::sdv::deterministic_cpu_work(100, 7),
        "CPU work result is deterministic for equal seed and iterations");

  options.tracing_enabled = false;
  VehicleServiceFramework untraced(options);
  check(untraced.register_service("compute", handler) && untraced.start(),
        "untraced service runtime starts");
  check(untraced.dispatch("compute", request(10, 0)) == DispatchResult::Accepted,
        "untraced workload request accepted");
  check(untraced.wait_idle(std::chrono::seconds(2)), "untraced workload drains");
  untraced.stop();
  check(untraced.trace_snapshot().empty() && untraced.counts().trace_dropped == 0,
        "tracing-off records no events and reports no trace loss");
}

}

int main() {
  test_lifecycle_and_bounded_queue();
  test_ttl_before_and_after_work();
  test_fifo_priority_and_edf_baselines();
  test_multiworker_service_dispatch();
  test_runtime_configuration_bounds();
  test_trace_toggle_and_deterministic_cpu_work();
  return failures == 0 ? 0 : 1;
}
