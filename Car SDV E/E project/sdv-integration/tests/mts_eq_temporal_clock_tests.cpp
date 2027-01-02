#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>

using namespace zonalsdv::sdv;

struct Observation {
  RuntimeCounts counts;
  unsigned handled;
  bool idle;
  std::vector<zonalsdv::common::TerminalOutcome> terminals;
};

Observation run(const MtsEqLevel level, const std::uint64_t dequeue_sample) {
  RuntimeOptions options;
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.release_forecasts = {{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000}};
  options.periodic_forecast_descriptors = {{"a", "run", 1, 100, 99, 1, 1, 10}};
  options.mts_eq_level = level;
  std::atomic<unsigned> calls{0};
  options.monotonic_clock = [&] {
    const auto call = calls.fetch_add(1);
    return call >= 3 ? dequeue_sample : std::uint64_t{10};
  };
  VehicleServiceFramework runtime(options);
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start());
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 1, 0, 10, 0};
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  const bool idle = runtime.wait_idle(std::chrono::milliseconds{500});
  runtime.stop();
  return {runtime.counts(), handled.load(), idle, runtime.terminal_outcomes()};
}

int main() {
  for (const auto sample : {std::uint64_t{0}, std::uint64_t{9}}) {
    const auto reference = run(MtsEqLevel::Reference, sample);
    const auto current = run(MtsEqLevel::CertifiedBoundary, sample);
    assert(!reference.idle && !current.idle);
    assert(reference.counts.clock_failed && current.counts.clock_failed);
    assert(reference.counts.dispatch_clock_unavailable == 1 &&
           current.counts.dispatch_clock_unavailable == 1);
    assert(reference.counts.unfinished_after_drain == 1 &&
           current.counts.unfinished_after_drain == 1);
    assert(reference.handled == 0 && current.handled == 0);
    assert(reference.terminals.empty() && current.terminals.empty());
    assert(current.counts.mts_eq_temporal_uses == 0 &&
           current.counts.mts_eq_temporal_commit_checks == 0);
  }
  const auto before = run(MtsEqLevel::CertifiedBoundary, 29);
  assert(before.idle && before.handled == 1 && before.terminals.size() == 1);
  const auto at = run(MtsEqLevel::CertifiedBoundary, 30);
  assert(at.idle && at.handled == 0 && at.terminals.size() == 1);
  assert(at.terminals[0].reason == zonalsdv::common::TerminalReason::TtlExpiredBeforeWork);

  RuntimeOptions default_clock;
  const auto now = monotonic_now_ns();
  default_clock.queue_capacity = 2;
  default_clock.policy = SchedulingPolicy::Pcas;
  default_clock.pcas = PcasOptions{ReleaseAwareOptions{1'000'000'000, 1'000'000'000, 1, 1'000'000'000}, 3, 1000};
  default_clock.release_forecasts = {{now, now + 1'000'000'000, 1, 0, {"default", 0, "run"}, now, 1000}};
  default_clock.periodic_forecast_descriptors = {{"default", "run", now, 1'000'000'000, 1'000'000'000, 1, 1, 1}};
  default_clock.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  VehicleServiceFramework runtime(default_clock);
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start());
  RuntimeRequest request{{{"default", 0, "run"}, now, now + 1'000'000'000, now + 1'000'000'000},
                         now, 0, 1, 0};
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  runtime.stop();
  assert(handled == 1 && runtime.terminal_outcomes().size() == 1);
  assert(runtime.counts().mts_eq_temporal_uses == 0 &&
         runtime.counts().mts_eq_temporal_commit_checks == 0);
}
