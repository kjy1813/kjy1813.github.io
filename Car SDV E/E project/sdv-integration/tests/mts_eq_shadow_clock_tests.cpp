#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <optional>

using namespace zonalsdv::sdv;

struct Observation {
  RuntimeCounts counts;
  unsigned handled;
  std::uint64_t clock_calls;
  std::optional<zonalsdv::common::TerminalReason> reason;
};

Observation run(MtsEqLevel level) {
  RuntimeOptions options;
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.release_forecasts = {{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000}};
  options.periodic_forecast_descriptors = {{"a", "run", 1, 100, 99, 1, 1, 10}};
  options.mts_eq_level = level;
  std::atomic<std::uint64_t> calls{0};
  options.monotonic_clock = [&calls] {
    return calls.fetch_add(1) >= 4 ? std::uint64_t{31} : std::uint64_t{10};
  };
  VehicleServiceFramework runtime(options);
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start());
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 1, 0, 10, 0};
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  runtime.stop();
  const auto outcomes = runtime.terminal_outcomes();
  assert(outcomes.size() == 1);
  return {runtime.counts(), handled.load(), calls.load(), outcomes[0].reason};
}

int main() {
  const auto reference = run(MtsEqLevel::Reference);
  const auto shadow = run(MtsEqLevel::CertifiedBoundary);
  assert(reference.handled == 1);
  assert(reference.reason == zonalsdv::common::TerminalReason::TtlExpiredAfterWork);
  assert(shadow.handled == reference.handled);
  assert(shadow.clock_calls == reference.clock_calls);
  assert(shadow.reason == reference.reason);
  assert(shadow.counts.mts_eq_temporal_uses == 0);
  assert(shadow.counts.mts_eq_temporal_commit_checks == 0);
}
