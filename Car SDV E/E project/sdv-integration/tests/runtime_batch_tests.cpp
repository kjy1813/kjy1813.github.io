#include "sdv/runtime.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace {

using zonalsdv::common::Accounting;
using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::account_terminal_outcomes;
using zonalsdv::sdv::BatchDispatchItem;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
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

RuntimeRequest request(const std::uint64_t sequence,
                       const std::uint64_t scheduled_release_ns,
                       const std::uint64_t actual_release_ns,
                       const std::uint64_t deadline_offset_ns,
                       const std::optional<std::uint64_t> ttl_expiry_ns =
                           std::nullopt) {
  return {JobRelease{JobId{"control", sequence, "batch-run"},
                     scheduled_release_ns,
                     scheduled_release_ns + deadline_offset_ns,
                     ttl_expiry_ns},
          actual_release_ns, 0};
}

BatchDispatchItem item(RuntimeRequest runtime_request,
                       const char* service_id = "control") {
  return BatchDispatchItem{service_id, std::move(runtime_request)};
}

void test_idle_worker_observes_complete_batch_and_edf_order() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 3;
  options.policy = SchedulingPolicy::EarliestDeadlineFirst;
  options.tracing_enabled = true;
  options.trace_capacity = 16;
  VehicleServiceFramework runtime(options);
  std::vector<std::uint64_t> execution_order;
  check(runtime.register_service("control", [&](const RuntimeRequest& value) {
          execution_order.push_back(value.release.id.sequence);
        }) && runtime.start(),
        "batch EDF fixture starts with an idle worker");

  const auto release_ns = monotonic_now_ns();
  const auto results = runtime.dispatch_same_release_batch(
      {item(request(1, release_ns, release_ns, 8'000'000)),
       item(request(2, release_ns, release_ns, 5'000'000)),
       item(request(3, release_ns, release_ns, 2'000'000))});
  check(results == std::vector<DispatchResult>(3, DispatchResult::Accepted),
        "equal-release batch accepts every fitting item");
  check(runtime.wait_idle(std::chrono::seconds{2}),
        "equal-release batch drains");
  runtime.stop();
  check(execution_order == std::vector<std::uint64_t>{3, 2, 1},
        "EDF sees the complete group and selects its earliest deadline first");

  const auto trace = runtime.trace_snapshot();
  const auto first_dequeue = std::find_if(
      trace.begin(), trace.end(),
      [](const auto& event) { return event.stage == TraceStage::Dequeued; });
  check(first_dequeue != trace.end() &&
            std::count_if(trace.begin(), first_dequeue, [](const auto& event) {
              return event.stage == TraceStage::Enqueued;
            }) == 3 &&
            first_dequeue->id.sequence == 3,
        "idle worker cannot dequeue a prefix before all batch enqueues complete");
}

void test_mixed_release_batch_is_rejected_without_admission() {
  RuntimeOptions options;
  options.queue_capacity = 2;
  options.tracing_enabled = true;
  options.trace_capacity = 8;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "mixed-release fixture starts");
  const auto release_ns = monotonic_now_ns();
  const auto results = runtime.dispatch_same_release_batch(
      {item(request(1, release_ns, release_ns, 1'000'000'000)),
       item(request(2, release_ns + 1, release_ns + 1, 1'000'000'000))});
  check(results == std::vector<DispatchResult>(2,
                                                DispatchResult::InvalidRequest),
        "mixed scheduled releases reject the whole batch");
  check(runtime.counts().released == 0 && runtime.queue_depth() == 0 &&
            runtime.terminal_outcomes().empty() &&
            runtime.trace_snapshot().empty(),
        "mixed scheduled-release rejection has no admission side effects");
  runtime.stop();
}

void test_ordered_partial_results_preserve_existing_semantics() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 2;
  options.tracing_enabled = true;
  options.trace_capacity = 3;
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("control", [](const RuntimeRequest&) {}) &&
            runtime.start(),
        "partial-admission fixture starts");
  const auto release_ns = monotonic_now_ns();
  const auto deadline = 1'000'000'000ULL;
  const auto results = runtime.dispatch_same_release_batch(
      {item(request(0, release_ns, release_ns, deadline)),
       item(request(0, release_ns, release_ns, deadline)),
       item(request(1, release_ns, release_ns - 1, deadline)),
       item(request(2, release_ns, release_ns + 1, deadline,
                    release_ns + 1)),
       item(request(3, release_ns, release_ns, deadline)),
       item(request(4, release_ns, release_ns, deadline)),
       item(request(5, release_ns, release_ns, deadline), "unknown")});
  const std::vector<DispatchResult> expected{
      DispatchResult::Accepted,       DispatchResult::DuplicateJob,
      DispatchResult::InvalidRequest, DispatchResult::Expired,
      DispatchResult::Accepted,       DispatchResult::QueueFull,
      DispatchResult::UnknownService};
  check(results == expected,
        "batch returns deterministic per-item invalid, duplicate, TTL, full, and service results");
  check(runtime.wait_idle(std::chrono::seconds{2}),
        "partially admitted batch drains");
  runtime.stop();

  const auto counts = runtime.counts();
  check(counts.released == 4 && counts.expired_before_work == 1 &&
            counts.queue_full == 1 && counts.dropped == 1 &&
            counts.completed_on_time + counts.late == 2,
        "partial admission preserves release and terminal counters");
  const std::vector<JobRelease> releases{
      request(0, release_ns, release_ns, deadline).release,
      request(2, release_ns, release_ns + 1, deadline, release_ns + 1).release,
      request(3, release_ns, release_ns, deadline).release,
      request(4, release_ns, release_ns, deadline).release};
  const auto accounting_result =
      account_terminal_outcomes(releases, runtime.terminal_outcomes());
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr && accounting->released == 4 &&
            accounting->expired == 1 && accounting->dropped == 1 &&
            accounting->completed_on_time + accounting->late == 2,
        "partial batch has one terminal outcome for every admitted identity");
  check(runtime.trace_snapshot().size() == 3 && counts.trace_dropped == 8,
        "batch trace loss is exact and independent of terminal accounting");
}

}

int main() {
  test_idle_worker_observes_complete_batch_and_edf_order();
  test_mixed_release_batch_is_rejected_without_admission();
  test_ordered_partial_results_preserve_existing_semantics();
  return failures == 0 ? 0 : 1;
}
