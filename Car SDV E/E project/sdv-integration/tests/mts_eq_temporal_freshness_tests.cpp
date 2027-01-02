#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <memory>
#include <string_view>

using namespace zonalsdv::sdv;

struct Result {
  RuntimeCounts counts;
  zonalsdv::common::TerminalOutcome terminal;
  FreshnessCheck freshness;
  unsigned handled;
  unsigned clock_calls;
};

Result run(const MtsEqLevel level, const std::string_view mode) {
  std::atomic<unsigned> clock_calls{0};
  RuntimeOptions options;
  options.queue_capacity = 1;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = level;
  options.monotonic_clock = [&] { ++clock_calls; return std::uint64_t{10}; };
  VehicleServiceFramework runtime(options);
  const TimestampOffsets offsets{-9, -1, 90, 20, -9, 90, -9};
  const auto issued = runtime.issue_timestamp_capability(offsets);
  assert(issued);
  const auto tag = std::make_shared<const TimestampCapability>(*issued);
  ReleaseForecast forecast{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000, tag};
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 9, 0, 10, 0, {}, tag};
  const auto timestamp = mode == "normal" ? 9U : mode == "arbitrary" ? 2U :
                         mode == "stale" ? 1U : 99999U;
  request.result_freshness = ResultFreshnessSpec{
      {"source", "signal", 0, timestamp, mode == "cross" ? "remote" : "local"},
      "local", mode == "stale" ? 3U : 10U, 0, 0};
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start_paused());
  assert(runtime.configure_release_forecasts({forecast}, {{"a", "run", 1, 100, 99, 1, 1, 10}}));
  assert(runtime.release_workers());
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  runtime.stop();
  const auto terminals = runtime.terminal_outcomes();
  const auto checks = runtime.freshness_checks_snapshot();
  assert(terminals.size() == 1 && checks.size() == 1);
  return {runtime.counts(), terminals[0], checks[0], handled.load(), clock_calls.load()};
}

int main() {
  for (const std::string_view mode : {"normal", "arbitrary", "stale", "cross"}) {
    const auto reference = run(MtsEqLevel::Reference, mode);
    const auto temporal = run(MtsEqLevel::CertifiedBoundary, mode);
    assert(temporal.counts.mts_eq_temporal_uses == 0 && temporal.counts.mts_eq_temporal_commit_checks == 0);
    assert(temporal.handled == reference.handled && temporal.handled == 1);
    assert(temporal.clock_calls == reference.clock_calls);
    assert(temporal.terminal.status == reference.terminal.status &&
           temporal.terminal.reason == reference.terminal.reason &&
           temporal.terminal.terminal_ns == reference.terminal.terminal_ns &&
           temporal.terminal.work_completion_ns == reference.terminal.work_completion_ns &&
           temporal.terminal.result_delivery_ns == reference.terminal.result_delivery_ns);
    assert(temporal.counts.deadline_miss_count == reference.counts.deadline_miss_count);
    assert(temporal.freshness.outcome == reference.freshness.outcome &&
           temporal.freshness.unknown_reason == reference.freshness.unknown_reason &&
           temporal.freshness.age_ns == reference.freshness.age_ns);
    if (mode == "stale") assert(temporal.freshness.outcome == FreshnessOutcome::Stale);
    else if (mode == "cross") assert(temporal.freshness.outcome == FreshnessOutcome::Unknown);
    else assert(temporal.freshness.outcome == FreshnessOutcome::Valid);
  }
}
