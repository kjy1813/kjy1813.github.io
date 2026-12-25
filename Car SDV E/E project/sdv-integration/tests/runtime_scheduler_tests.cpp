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
using zonalsdv::sdv::DispatchTelemetryOutcome;
using zonalsdv::sdv::DispatchWakeReason;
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
  std::atomic<std::uint64_t> thread_cpu_calls{0};
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  options.thread_cpu_clock = [&] {
    return std::optional<std::uint64_t>{
        100 + thread_cpu_calls.fetch_add(1) * 100};
  };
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
    check(*worker_start->thread_cpu_timestamp_ns == 200 &&
              *terminal->thread_cpu_timestamp_ns == 300 &&
              thread_cpu_calls.load() == 3,
          "worker CPU endpoints are sampled at start and completion boundaries");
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

void test_decision_timing_brackets_only_the_under_lock_scheduler_call() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    switch (clock_calls.fetch_add(1)) {
      case 0: return std::uint64_t{100};
      case 1: return std::uint64_t{200};
      case 2: return std::uint64_t{230};
      case 3: return std::uint64_t{240};
      case 4: return std::uint64_t{250};
      case 5: return std::uint64_t{260};
      case 6: return std::uint64_t{270};
      case 7: return std::uint64_t{280};
      default: return std::uint64_t{290};
    }
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "decision timing fixture starts");
  std::this_thread::sleep_for(std::chrono::milliseconds{20});
  check(runtime.dispatch("control", request(0, 0, 1'000)) ==
            DispatchResult::Accepted &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "decision timing fixture dispatches after a pre-lock worker wait");
  runtime.stop();
  std::optional<TraceEvent> dequeued;
  std::optional<TraceEvent> started;
  for (const auto& event : runtime.trace_snapshot()) {
    if (event.stage == TraceStage::Dequeued) dequeued = event;
    if (event.stage == TraceStage::Started) started = event;
  }
  check(dequeued && dequeued->decision_started_ns == 240 &&
            dequeued->decision_completed_ns == 250 &&
            *dequeued->decision_completed_ns - *dequeued->decision_started_ns == 10,
        "decision timing starts after lock reacquisition and ends before dequeue work");
  check(dequeued && started && dequeued->timestamp_ns == 260 &&
            started->timestamp_ns == 270,
        "dequeue is timestamped after removal and start immediately before handler");
}

void test_ttl_expiring_during_decision_never_reaches_handler() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    switch (clock_calls.fetch_add(1)) {
      case 0: return std::uint64_t{100};
      case 1: return std::uint64_t{200};
      case 2: return std::uint64_t{230};
      default: return std::uint64_t{300};
    }
  };
  VehicleServiceFramework runtime(options);
  std::atomic<std::size_t> handler_calls{0};
  check(runtime.register_service("control", [&](const RuntimeRequest&) {
          handler_calls.fetch_add(1);
        }) && runtime.start(),
        "decision TTL fixture starts");
  auto expiring = request(0, 0, 1'000);
  expiring.release.ttl_expiry_ns = 220;
  check(runtime.dispatch("control", std::move(expiring)) ==
            DispatchResult::Accepted &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "decision TTL fixture reaches a terminal state");
  runtime.stop();
  const auto counts = runtime.counts();
  const auto outcomes = runtime.terminal_outcomes();
  check(handler_calls.load() == 0 && counts.expired_before_work == 1 &&
            outcomes.size() == 1 &&
            outcomes.front().status ==
                zonalsdv::common::TerminalStatus::Expired &&
            outcomes.front().reason ==
                zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
        "TTL expiring during scheduler selection is expired before work");
}

void test_wait_and_selected_decisions_have_complete_bounded_events() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.policy = SchedulingPolicy::FixedLookaheadGuard;
  options.tracing_enabled = true;
  options.trace_capacity = 16;
  options.release_aware = zonalsdv::sdv::ReleaseAwareOptions{100, 0, 10, 500};
  options.release_forecasts = {
      {100, 1'000, 0, 0, JobId{"control", 0, "run-1"}},
      {205, 1'000, 0, 1, JobId{"control", 1, "run-1"}},
  };
  std::mutex clock_mutex;
  std::condition_variable clock_changed;
  bool idle_start_sampled = false;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    const auto call = clock_calls.fetch_add(1);
    if (call == 0) {
      {
        std::lock_guard lock(clock_mutex);
        idle_start_sampled = true;
      }
      clock_changed.notify_all();
    }
    switch (call) {
      case 0: return std::uint64_t{50};
      case 1: return std::uint64_t{100};
      case 2: return std::uint64_t{150};
      case 3: return std::uint64_t{200};
      case 4: return std::uint64_t{210};
      case 5: return std::uint64_t{220};
      case 6: return std::uint64_t{230};
      case 7: return std::uint64_t{240};
      case 8: return std::uint64_t{250};
      case 9: return std::uint64_t{260};
      default: return std::uint64_t{270};
    }
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "dispatch telemetry fixture starts");
  {
    std::unique_lock lock(clock_mutex);
    check(clock_changed.wait_for(lock, std::chrono::seconds{2},
                                 [&] { return idle_start_sampled; }),
          "dispatch telemetry worker reaches no-ready wait");
  }
  auto item = request(0, 0, 1'000);
  item.estimated_cost_ns = 0;
  item.forecast_index = 0;
  check(runtime.dispatch_same_release_batch({{"control", std::move(item)}}) ==
            std::vector<DispatchResult>{DispatchResult::Accepted} &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "dispatch telemetry fixture drains after one bounded wait");
  runtime.stop();
  const auto events = runtime.dispatch_telemetry_snapshot();
  const auto wait = std::find_if(events.begin(), events.end(), [](const auto& event) {
    return event.outcome == DispatchTelemetryOutcome::Wait;
  });
  const auto selected = std::find_if(events.begin(), events.end(), [](const auto& event) {
    return event.outcome == DispatchTelemetryOutcome::Selected;
  });
  const bool wait_complete = wait != events.end() &&
      wait->decision_started_ns == 200 &&
      wait->decision_completed_ns == 210 &&
      wait->requested_wake_ns == 205 && wait->actual_resume_ns == 220 &&
      wait->wake_reason == DispatchWakeReason::RequestedDeadline;
  const bool selected_complete = selected != events.end() &&
      selected->selected_id && selected->selected_id->task_id == "control" &&
      selected->selected_id->sequence == 0 &&
      selected->selected_id->run_id == "run-1" &&
      selected->decision_started_ns == 230 &&
      selected->decision_completed_ns == 240 &&
      !selected->requested_wake_ns && !selected->actual_resume_ns &&
      selected->wake_reason == DispatchWakeReason::NotApplicable;
  check(wait_complete && selected_complete,
        "wait and selected next_dispatch outcomes retain complete bounded telemetry");
}

void test_dispatch_telemetry_loss_is_counted_explicitly() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 0;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start() &&
            runtime.dispatch("control", request(0, 0)) ==
                DispatchResult::Accepted &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "dispatch telemetry loss fixture drains");
  runtime.stop();
  check(runtime.dispatch_telemetry_snapshot().empty() &&
            runtime.counts().dispatch_telemetry_dropped == 1 &&
            runtime.counts().no_ready_idle_telemetry_dropped == 1,
        "bounded dispatch telemetry reports an unavailable selected event");
}

void test_no_ready_idle_wakes_for_admission_with_exact_wait_bounds() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 16;
  std::mutex clock_mutex;
  std::condition_variable clock_changed;
  bool idle_start_sampled = false;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    const auto call = clock_calls.fetch_add(1);
    if (call == 0) {
      {
        std::lock_guard lock(clock_mutex);
        idle_start_sampled = true;
      }
      clock_changed.notify_all();
    }
    return std::uint64_t{100 + call * 100};
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "no-ready admission fixture starts");
  {
    std::unique_lock lock(clock_mutex);
    check(clock_changed.wait_for(lock, std::chrono::seconds{2},
                                 [&] { return idle_start_sampled; }),
          "worker reaches the empty-queue wait before admission");
  }
  check(runtime.dispatch("control", request(0, 0, 1'000)) ==
            DispatchResult::Accepted &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "admission wakes and drains the no-ready worker");
  runtime.stop();
  const auto events = runtime.dispatch_telemetry_snapshot();
  const auto idle = std::find_if(events.begin(), events.end(), [](const auto& event) {
    return event.outcome == DispatchTelemetryOutcome::NoReadyIdle &&
           event.wake_reason == DispatchWakeReason::Admission;
  });
  check(idle != events.end() && !idle->decision_started_ns &&
            !idle->decision_completed_ns && idle->idle_started_ns == 100 &&
            idle->actual_resume_ns == 300 && !idle->requested_wake_ns,
        "NO_READY_IDLE brackets only the condition-variable wait woken by admission");
}

void test_no_ready_idle_wakes_for_stop() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 4;
  std::mutex clock_mutex;
  std::condition_variable clock_changed;
  bool idle_start_sampled = false;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    const auto call = clock_calls.fetch_add(1);
    if (call == 0) {
      {
        std::lock_guard lock(clock_mutex);
        idle_start_sampled = true;
      }
      clock_changed.notify_all();
    }
    return std::uint64_t{100 + call * 100};
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "no-ready stop fixture starts");
  {
    std::unique_lock lock(clock_mutex);
    check(clock_changed.wait_for(lock, std::chrono::seconds{2},
                                 [&] { return idle_start_sampled; }),
          "worker reaches the empty-queue wait before stop");
  }
  runtime.stop();
  const auto events = runtime.dispatch_telemetry_snapshot();
  check(events.size() == 1 &&
            events.front().outcome == DispatchTelemetryOutcome::NoReadyIdle &&
            events.front().idle_started_ns == 100 &&
            events.front().actual_resume_ns == 200 &&
            events.front().wake_reason == DispatchWakeReason::Stopping,
        "NO_READY_IDLE records a stop wake after lock reacquisition");
}

void test_no_ready_idle_resume_clock_failure_has_no_fake_timestamp() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.tracing_enabled = true;
  options.trace_capacity = 4;
  std::mutex clock_mutex;
  std::condition_variable clock_changed;
  bool idle_start_sampled = false;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    const auto call = clock_calls.fetch_add(1);
    if (call == 0) {
      {
        std::lock_guard lock(clock_mutex);
        idle_start_sampled = true;
      }
      clock_changed.notify_all();
      return std::uint64_t{100};
    }
    if (call == 1) return std::uint64_t{200};
    return std::uint64_t{0};
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "no-ready clock-failure fixture starts");
  {
    std::unique_lock lock(clock_mutex);
    check(clock_changed.wait_for(lock, std::chrono::seconds{2},
                                 [&] { return idle_start_sampled; }),
          "worker reaches the empty-queue wait before clock failure");
  }
  check(runtime.dispatch("control", request(0, 0, 1'000)) ==
            DispatchResult::Accepted &&
            !runtime.wait_idle(std::chrono::milliseconds{200}),
        "idle resume clock failure invalidates admitted work");
  runtime.stop();
  const auto events = runtime.dispatch_telemetry_snapshot();
  check(events.size() == 1 &&
            events.front().outcome == DispatchTelemetryOutcome::NoReadyIdle &&
            events.front().idle_started_ns == 100 &&
            !events.front().actual_resume_ns &&
            events.front().wake_reason == DispatchWakeReason::ClockUnavailable &&
            runtime.counts().no_ready_idle_clock_unavailable == 1,
        "NO_READY_IDLE clock failure retains start and invents no resume");
}

void test_wait_resume_clock_failure_is_explicit_without_fake_timestamp() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.policy = SchedulingPolicy::FixedLookaheadGuard;
  options.tracing_enabled = true;
  options.trace_capacity = 16;
  options.release_aware = zonalsdv::sdv::ReleaseAwareOptions{100, 0, 10, 500};
  options.release_forecasts = {
      {100, 1'000, 0, 0, JobId{"control", 0, "run-1"}},
      {205, 1'000, 0, 1, JobId{"control", 1, "run-1"}},
  };
  std::mutex clock_mutex;
  std::condition_variable clock_changed;
  bool idle_start_sampled = false;
  std::atomic<std::size_t> clock_calls{0};
  options.monotonic_clock = [&] {
    const auto call = clock_calls.fetch_add(1);
    if (call == 0) {
      {
        std::lock_guard lock(clock_mutex);
        idle_start_sampled = true;
      }
      clock_changed.notify_all();
    }
    switch (call) {
      case 0: return std::uint64_t{50};
      case 1: return std::uint64_t{100};
      case 2: return std::uint64_t{150};
      case 3: return std::uint64_t{200};
      case 4: return std::uint64_t{210};
      default: return std::uint64_t{0};
    }
  };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "wait resume clock-failure fixture starts");
  {
    std::unique_lock lock(clock_mutex);
    check(clock_changed.wait_for(lock, std::chrono::seconds{2},
                                 [&] { return idle_start_sampled; }),
          "clock-failure worker reaches no-ready wait");
  }
  auto item = request(0, 0, 1'000);
  item.estimated_cost_ns = 0;
  item.forecast_index = 0;
  const auto result = runtime.dispatch_same_release_batch(
      {{"control", std::move(item)}});
  check(result == std::vector<DispatchResult>{DispatchResult::Accepted} &&
            !runtime.wait_idle(std::chrono::milliseconds{200}),
        "wait resume clock failure invalidates the run");
  runtime.stop();
  const auto events = runtime.dispatch_telemetry_snapshot();
  const auto wait = std::find_if(events.begin(), events.end(), [](const auto& event) {
    return event.outcome == DispatchTelemetryOutcome::Wait;
  });
  check(wait != events.end() && wait->decision_started_ns == 200 &&
            wait->decision_completed_ns == 210 &&
            wait->requested_wake_ns == 205 && !wait->actual_resume_ns &&
            wait->wake_reason == DispatchWakeReason::ClockUnavailable &&
            runtime.counts().dispatch_clock_unavailable == 1,
        "wait resume clock failure retains bounds and marks resume unavailable");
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
  test_decision_timing_brackets_only_the_under_lock_scheduler_call();
  test_ttl_expiring_during_decision_never_reaches_handler();
  test_wait_and_selected_decisions_have_complete_bounded_events();
  test_dispatch_telemetry_loss_is_counted_explicitly();
  test_no_ready_idle_wakes_for_admission_with_exact_wait_bounds();
  test_no_ready_idle_wakes_for_stop();
  test_no_ready_idle_resume_clock_failure_has_no_fake_timestamp();
  test_wait_resume_clock_failure_is_explicit_without_fake_timestamp();
  return failures == 0 ? 0 : 1;
}
