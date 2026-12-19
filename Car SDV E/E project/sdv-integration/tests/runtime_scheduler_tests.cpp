#include "sdv/runtime.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <tuple>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::ServiceHandler;
using zonalsdv::sdv::TraceEvent;
using zonalsdv::sdv::TraceStage;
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

RuntimeRequest request(const std::uint64_t sequence, const std::int32_t priority,
                       const std::uint64_t deadline_ns = 1'000'000'000) {
  return {JobRelease{JobId{"control", sequence, "run-1"}, 100, deadline_ns,
                     std::nullopt},
          100, priority};
}

struct ScheduledOrder {
  std::vector<std::uint64_t> order;
  bool all_three_pending{false};
};

ScheduledOrder scheduled_order(const SchedulingPolicy policy) {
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
  const auto origin_ns = monotonic_now_ns();
  const auto request_from_origin =
      [&](const std::uint64_t sequence, const std::int32_t priority,
          const std::uint64_t deadline_offset_ns) {
        return RuntimeRequest{
            JobRelease{JobId{"control", sequence, "run-1"}, origin_ns,
                       origin_ns + deadline_offset_ns, std::nullopt},
            origin_ns, priority};
      };
  if (runtime.dispatch("control", request_from_origin(0, 0, 1'000'000'000)) !=
      DispatchResult::Accepted) {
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
      runtime.dispatch("control", request_from_origin(1, 1, 8'000'000)) ==
          DispatchResult::Accepted &&
      runtime.dispatch("control", request_from_origin(2, 9, 5'000'000)) ==
          DispatchResult::Accepted &&
      runtime.dispatch("control", request_from_origin(3, 3, 2'000'000)) ==
          DispatchResult::Accepted;
  const auto all_three_pending = runtime.queue_depth() == 3;
  {
    std::lock_guard lock(gate_mutex);
    release_first = true;
  }
  gate_changed.notify_all();
  const auto drained = runtime.wait_idle(std::chrono::seconds(2));
  runtime.stop();
  if (!accepted || !drained) return {};
  return {std::move(order), all_three_pending};
}

void test_fifo_priority_and_edf_baselines() {
  const std::vector<std::uint64_t> fifo_expected{1, 2, 3};
  const std::vector<std::uint64_t> priority_expected{2, 3, 1};
  const std::vector<std::uint64_t> edf_expected{3, 2, 1};
  const auto fifo = scheduled_order(SchedulingPolicy::Fifo);
  const auto priority = scheduled_order(SchedulingPolicy::StaticPriority);
  const auto edf = scheduled_order(SchedulingPolicy::EarliestDeadlineFirst);
  check(fifo.all_three_pending && priority.all_three_pending && edf.all_three_pending,
        "scheduler conflict fixture observes all three jobs pending before release");
  check(fifo.order == fifo_expected,
        "FIFO chooses A first from the priority/deadline conflict");
  check(priority.order == priority_expected,
        "static-priority chooses B first from the priority/deadline conflict");
  check(edf.order == edf_expected,
        "EDF chooses C first from the priority/deadline conflict");
}

std::vector<std::uint64_t> tied_order(const SchedulingPolicy policy) {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 4;
  options.policy = policy;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool blocker_started = false;
  bool release_blocker = false;
  std::vector<std::uint64_t> order;
  const ServiceHandler handler = [&](const RuntimeRequest& item) {
    if (item.release.id.sequence == 0) {
      std::unique_lock lock(gate_mutex);
      blocker_started = true;
      gate_changed.notify_all();
      gate_changed.wait(lock, [&] { return release_blocker; });
      return;
    }
    order.push_back(item.release.id.sequence);
  };
  if (!runtime.register_service("control", handler) || !runtime.start()) return {};
  if (runtime.dispatch("control", request(0, 0, 10'000)) !=
      DispatchResult::Accepted) {
    runtime.stop();
    return {};
  }
  {
    std::unique_lock lock(gate_mutex);
    if (!gate_changed.wait_for(lock, std::chrono::seconds(2),
                               [&] { return blocker_started; })) {
      release_blocker = true;
      lock.unlock();
      gate_changed.notify_all();
      runtime.stop();
      return {};
    }
  }
  for (std::uint64_t sequence = 1; sequence <= 3; ++sequence) {
    if (runtime.dispatch("control", request(sequence, 5, 500)) !=
        DispatchResult::Accepted) {
      runtime.stop();
      return {};
    }
  }
  {
    std::lock_guard lock(gate_mutex);
    release_blocker = true;
  }
  gate_changed.notify_all();
  const auto drained = runtime.wait_idle(std::chrono::seconds(2));
  runtime.stop();
  return drained ? order : std::vector<std::uint64_t>{};
}

void test_policy_ties_preserve_enqueue_order() {
  const std::vector<std::uint64_t> expected{1, 2, 3};
  check(tied_order(SchedulingPolicy::StaticPriority) == expected,
        "equal static priorities use FIFO enqueue order");
  check(tied_order(SchedulingPolicy::EarliestDeadlineFirst) == expected,
        "equal EDF deadlines use FIFO enqueue order");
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
  std::set<std::tuple<std::string, std::string, std::uint64_t>> identities;
  for (const auto& outcome : runtime.terminal_outcomes()) {
    identities.emplace(outcome.id.run_id, outcome.id.task_id, outcome.id.sequence);
  }
  check(identities.size() == 8,
        "multi-worker terminal ledger preserves every exact job identity once");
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
  check(traced.trace_snapshot().size() == 16,
        "tracing records enqueue/dequeue/start/terminal events");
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

void test_queue_contention_and_trace_stage_semantics() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 2;
  options.tracing_enabled = true;
  options.trace_capacity = 32;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool blocker_started = false;
  bool release_blocker = false;
  const ServiceHandler handler = [&](const RuntimeRequest& item) {
    if (item.release.id.sequence != 0) return;
    std::unique_lock lock(gate_mutex);
    blocker_started = true;
    gate_changed.notify_all();
    gate_changed.wait(lock, [&] { return release_blocker; });
  };
  check(runtime.register_service("control", handler) && runtime.start(),
        "contention fixture starts one blocked worker");
  check(runtime.dispatch("control", request(0, 0)) == DispatchResult::Accepted,
        "contention blocker is accepted");
  {
    std::unique_lock lock(gate_mutex);
    check(gate_changed.wait_for(lock, std::chrono::seconds(2),
                                [&] { return blocker_started; }),
          "contention blocker reaches worker start");
  }
  check(runtime.dispatch("control", request(1, 0)) == DispatchResult::Accepted &&
            runtime.dispatch("control", request(2, 0)) == DispatchResult::Accepted,
        "contention fixture fills the bounded pending queue");
  check(runtime.dispatch("control", request(3, 0)) == DispatchResult::QueueFull,
        "contention fixture observes queue-full admission");
  {
    std::lock_guard lock(gate_mutex);
    release_blocker = true;
  }
  gate_changed.notify_all();
  check(runtime.wait_idle(std::chrono::seconds(2)), "contended queue drains");
  runtime.stop();
  const auto counts = runtime.counts();
  check(counts.released == 4 && counts.queue_full == 1 &&
            counts.completed_on_time + counts.late == 3 &&
            counts.released == counts.completed_on_time + counts.late +
                                   counts.dropped + counts.expired_before_work +
                                   counts.expired_after_work +
                                   counts.unfinished_after_drain,
        "contended queue conserves every exact job identity");

  const auto trace = runtime.trace_snapshot();
  bool ordered = true;
  std::uint64_t previous_event_sequence = 0;
  bool first = true;
  for (const auto& event : trace) {
    if (!first && event.event_sequence <= previous_event_sequence) ordered = false;
    previous_event_sequence = event.event_sequence;
    first = false;
  }
  check(ordered, "trace event sequence is strictly increasing under runtime lock");
  std::vector<TraceStage> stages;
  std::vector<std::uint64_t> timestamps;
  bool telemetry_preserved = true;
  for (const auto& event : trace) {
    if (event.id.sequence == 1) {
      stages.push_back(event.stage);
      timestamps.push_back(event.timestamp_ns);
      telemetry_preserved = telemetry_preserved && event.enqueue_order == 1;
      if (event.stage == TraceStage::Enqueued) {
        telemetry_preserved = telemetry_preserved && event.queue_depth == 1 &&
                              event.active_workers == 1;
      }
    }
  }
  check(stages == std::vector<TraceStage>{TraceStage::Enqueued,
                                          TraceStage::Dequeued,
                                          TraceStage::Started,
                                          TraceStage::Late},
        "accepted job exposes enqueue/dequeue/worker-start/terminal stages");
  check(std::is_sorted(timestamps.begin(), timestamps.end()),
        "stage timestamps are nondecreasing from enqueue through terminal");
  check(telemetry_preserved,
        "trace preserves enqueue order, queue depth, and active-worker snapshots");
}

void test_wall_and_thread_cpu_are_separate() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool started = false;
  bool released = false;
  const ServiceHandler handler = [&](const RuntimeRequest&) {
    std::unique_lock lock(gate_mutex);
    started = true;
    gate_changed.notify_all();
    gate_changed.wait(lock, [&] { return released; });
  };
  check(runtime.register_service("control", handler) && runtime.start(),
        "CPU/wall fixture starts");
  check(runtime.dispatch("control", request(0, 0)) == DispatchResult::Accepted,
        "CPU/wall fixture accepts work");
  {
    std::unique_lock lock(gate_mutex);
    check(gate_changed.wait_for(lock, std::chrono::seconds(2), [&] { return started; }),
          "CPU/wall fixture reaches handler");
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  {
    std::lock_guard lock(gate_mutex);
    released = true;
  }
  gate_changed.notify_all();
  check(runtime.wait_idle(std::chrono::seconds(2)), "CPU/wall fixture drains");
  runtime.stop();
  std::optional<TraceEvent> worker_start;
  std::optional<TraceEvent> terminal;
  for (const auto& event : runtime.trace_snapshot()) {
    if (event.stage == TraceStage::Started) worker_start = event;
    if (event.stage == TraceStage::Late ||
        event.stage == TraceStage::CompletedOnTime) terminal = event;
  }
  const bool clocks_present = worker_start && terminal &&
                              worker_start->thread_cpu_timestamp_ns &&
                              terminal->thread_cpu_timestamp_ns;
  check(clocks_present, "worker stages carry CLOCK_THREAD_CPUTIME_ID samples");
  if (clocks_present) {
    const auto wall_ns = terminal->timestamp_ns - worker_start->timestamp_ns;
    const auto cpu_ns = *terminal->thread_cpu_timestamp_ns -
                        *worker_start->thread_cpu_timestamp_ns;
    check(wall_ns >= 20'000'000 && cpu_ns < wall_ns,
          "blocked handler wall interval exceeds its worker thread CPU interval");
  }
}

void test_trace_loss_has_explicit_missing_stage_semantics() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 2;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "trace-loss fixture starts");
  check(runtime.dispatch("control", request(0, 0)) == DispatchResult::Accepted,
        "trace-loss fixture accepts work");
  check(runtime.wait_idle(std::chrono::seconds(2)), "trace-loss fixture drains");
  runtime.stop();
  check(runtime.trace_snapshot().size() == 2 &&
            runtime.counts().trace_dropped == 2,
        "bounded trace reports exact missing-stage count separately from jobs");
  check(runtime.counts().released == 1 &&
            runtime.counts().completed_on_time + runtime.counts().late == 1,
        "trace loss does not alter terminal job accounting");
}

void test_runtime_and_trace_share_monotonic_clock_api() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "shared-clock fixture starts");
  const auto before_ns = monotonic_now_ns();
  check(runtime.dispatch("control", request(0, 0)) == DispatchResult::Accepted,
        "shared-clock fixture accepts work");
  check(runtime.wait_idle(std::chrono::seconds(2)), "shared-clock fixture drains");
  const auto after_ns = monotonic_now_ns();
  runtime.stop();
  bool trace_in_range = before_ns != 0 && after_ns >= before_ns;
  for (const auto& event : runtime.trace_snapshot()) {
    trace_in_range = trace_in_range && event.timestamp_ns >= before_ns &&
                     event.timestamp_ns <= after_ns;
  }
  check(trace_in_range,
        "runtime and trace timestamps use the exported CLOCK_MONOTONIC API");
}

}

int main() {
  test_fifo_priority_and_edf_baselines();
  test_policy_ties_preserve_enqueue_order();
  test_multiworker_service_dispatch();
  test_trace_toggle_and_deterministic_cpu_work();
  test_queue_contention_and_trace_stage_semantics();
  test_wall_and_thread_cpu_are_separate();
  test_trace_loss_has_explicit_missing_stage_semantics();
  test_runtime_and_trace_share_monotonic_clock_api();
  return failures == 0 ? 0 : 1;
}
