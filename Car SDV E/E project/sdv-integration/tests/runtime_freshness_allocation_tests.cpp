#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static std::size_t checks_unlocked(const VehicleServiceFramework& runtime) {
    return runtime.freshness_checks_.size();
  }
  static std::size_t terminals_unlocked(const VehicleServiceFramework& runtime) {
    return runtime.terminal_outcomes_.size();
  }
};
}

thread_local const zonalsdv::sdv::VehicleServiceFramework* observed_runtime = nullptr;
thread_local std::size_t fault_check_count = 0;
thread_local std::size_t fault_terminal_count = 0;

void* operator new(std::size_t size) {
  if (observed_runtime &&
      zonalsdv::sdv::ForecastIndexTestAccess::checks_unlocked(*observed_runtime) == fault_check_count &&
      zonalsdv::sdv::ForecastIndexTestAccess::terminals_unlocked(*observed_runtime) == fault_terminal_count) {
    throw std::bad_alloc{};
  }
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

int main(int argc, char** argv) {
  assert(argc == 3 || argc == 4);
  const std::string_view mode{argv[1]};
  const std::string_view arm{argv[2]};
  const std::string_view outcome = argc == 4 ? argv[3] : "valid";
  const bool prior = mode == "prior";
  const bool postterminal = mode == "postterminal";
  const std::size_t job_count = prior ? 3 : 2;
  const std::uint64_t fault_sequence = prior ? 1 : 0;
  const std::string task(80, 'a');
  std::atomic<unsigned> handled{0};
  std::atomic<std::uint64_t> now{100};
  RuntimeOptions options;
  options.queue_capacity = job_count;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = arm == "l0" ? MtsEqLevel::Reference : MtsEqLevel::CertifiedBoundary;
  options.tracing_enabled = postterminal;
  options.monotonic_clock = [&now] { return now.load(); };
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", [&](const RuntimeRequest& request) {
    ++handled;
    if (request.release.id.sequence == fault_sequence) {
      if (outcome == "late") now = 1100;
      fault_check_count = prior ? 2 : 1;
      fault_terminal_count = prior || postterminal ? 1 : 0;
      observed_runtime = &runtime;
    }
  }));
  assert(runtime.start_paused());
  const auto origin = runtime.issue_timestamp_origin();
  assert(origin);
  std::vector<ReleaseForecast> forecasts;
  std::vector<BatchDispatchItem> batch;
  for (std::size_t index = 0; index < job_count; ++index) {
    const auto plan = runtime.issue_timestamp_plan(*origin, {0, 900, std::nullopt}, {{task, index, "run"}, index});
    assert(plan);
    const auto event = runtime.issue_timestamp_event(*plan);
    assert(event);
    const auto forecast_tag = std::make_shared<const TimestampCapability>(plan->forecast());
    const auto event_tag = std::make_shared<const TimestampCapability>(*event);
    forecasts.push_back({100, 1000, 10, index, {task, index, "run"}, 100, 1000, forecast_tag});
    const bool target = index == fault_sequence;
    const auto source_time = target && outcome == "stale" ? 1U : 100U;
    const auto source_domain = target && outcome == "unknown" ? "remote" : "local";
    const auto freshness_limit = target && outcome == "late" ? 2000U : 1U;
    RuntimeRequest request{{{task, index, "run"}, 100, 1000, std::nullopt}, 100, 0, 10, index,
        ResultFreshnessSpec{{"src", "sig", index, source_time, source_domain}, "local", freshness_limit, 0, 0}, event_tag};
    batch.push_back({"svc", std::move(request)});
  }
  assert(runtime.configure_release_forecasts(forecasts, {{task, "run", 100, 1000, 900, job_count, job_count, 10}}));
  assert(runtime.release_workers());
  const auto admissions = runtime.dispatch_same_release_batch(std::move(batch));
  assert(admissions.size() == job_count);
  for (const auto admission : admissions) assert(admission == DispatchResult::Accepted);
  assert(!runtime.wait_idle(std::chrono::seconds{1}));
  runtime.stop();
  const auto counts = runtime.counts();
  const auto checks = runtime.freshness_checks_snapshot();
  const auto terminals = runtime.terminal_outcomes();
  const auto trace = runtime.trace_snapshot();
  const std::size_t committed = prior || postterminal ? 1 : 0;
  assert(counts.worker_allocation_failed && !counts.clock_failed && counts.released == job_count);
  assert(counts.trace_dropped == (postterminal ? 1U : 0U));
  assert(handled == fault_sequence + 1 && counts.unfinished_after_drain == job_count - committed);
  const bool committed_exception = postterminal && outcome != "valid";
  assert(counts.deadline_miss_count == job_count - committed + (committed_exception ? 1 : 0));
  assert(counts.completed_on_time == (committed && !committed_exception ? 1U : 0U));
  assert(counts.result_fresh_valid == (committed && (!postterminal || outcome == "valid" || outcome == "late") ? 1U : 0U));
  assert(counts.result_fresh_stale == (postterminal && outcome == "stale" ? 1U : 0U));
  assert(counts.result_fresh_unknown == (postterminal && outcome == "unknown" ? 1U : 0U));
  assert(counts.expired_after_work == (postterminal && outcome == "stale" ? 1U : 0U));
  assert(counts.dropped == (postterminal && outcome == "unknown" ? 1U : 0U));
  assert(counts.late == (postterminal && outcome == "late" ? 1U : 0U));
  assert(checks.size() == committed && terminals.size() == committed);
  if (postterminal) {
    assert(trace.size() == 4);
    assert(trace[0].stage == TraceStage::Enqueued && trace[0].id.sequence == 0);
    assert(trace[1].stage == TraceStage::Enqueued && trace[1].id.sequence == 1);
    assert(trace[2].stage == TraceStage::Dequeued && trace[2].id.sequence == 0);
    assert(trace[3].stage == TraceStage::Started && trace[3].id.sequence == 0);
    for (std::size_t index = 0; index < trace.size(); ++index) {
      assert(trace[index].event_sequence == index && trace[index].id.task_id == task &&
             trace[index].id.run_id == "run");
    }
  } else {
    assert(trace.empty());
  }
  if (committed) {
    const auto expected_freshness = !postterminal || outcome == "valid" || outcome == "late"
        ? FreshnessOutcome::Valid : outcome == "stale" ? FreshnessOutcome::Stale : FreshnessOutcome::Unknown;
    assert(checks[0].id.sequence == 0 && checks[0].outcome == expected_freshness);
    assert(terminals[0].id.sequence == 0 && terminals[0].terminal_ns == (postterminal && outcome == "late" ? 1100U : 100U));
    if (postterminal && outcome == "stale") {
      assert(terminals[0].status == zonalsdv::common::TerminalStatus::Expired &&
             terminals[0].reason == zonalsdv::common::TerminalReason::ResultFreshnessLimit);
    } else if (postterminal && outcome == "unknown") {
      assert(terminals[0].status == zonalsdv::common::TerminalStatus::Dropped &&
             terminals[0].reason == zonalsdv::common::TerminalReason::ResultClockUnknown);
    } else if (postterminal && outcome == "late") {
      assert(terminals[0].status == zonalsdv::common::TerminalStatus::Late && !terminals[0].reason);
    } else {
      assert(terminals[0].status == zonalsdv::common::TerminalStatus::CompletedOnTime && !terminals[0].reason);
    }
  }
  if (arm == "l3") assert(counts.mts_eq_temporal_uses == 0);
}
