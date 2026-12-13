#include "sdv/runtime.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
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
  test_fifo_priority_and_edf_baselines();
  test_multiworker_service_dispatch();
  test_trace_toggle_and_deterministic_cpu_work();
  return failures == 0 ? 0 : 1;
}
