#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <memory>
#include <string_view>

using namespace zonalsdv::sdv;

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  std::atomic<std::uint64_t> now{100};
  RuntimeOptions options;
  options.monotonic_clock = [&now] { return now.load(); };
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  VehicleServiceFramework runtime(options);
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  const TimestampJobIdentity identity{{"a", 0, "run"}, 0};
  std::shared_ptr<const TimestampCapability> forecast_tag;
  std::shared_ptr<const TimestampCapability> event_tag;
  if (mode == "legacy") {
    const auto legacy = runtime.issue_timestamp_capability({10, 10, 30, 25, 10, 30, 0});
    assert(legacy);
    forecast_tag = std::make_shared<const TimestampCapability>(*legacy);
    event_tag = forecast_tag;
  } else {
    const auto origin = runtime.issue_timestamp_origin();
    assert(origin);
    const auto plan = runtime.issue_timestamp_plan(*origin, {10, 30, 25}, identity);
    assert(plan);
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, identity));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"a", 0, "run"}, 1}));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"b", 0, "run"}, 0}));
    forecast_tag = std::make_shared<const TimestampCapability>(plan->forecast());
    now = 110;
    const auto event = runtime.issue_timestamp_event(*plan);
    assert(event);
    event_tag = std::make_shared<const TimestampCapability>(*event);
  }
  ReleaseForecast forecast{110, 130, 1, 0, identity.id, 100, 1000, forecast_tag};
  RuntimeRequest request{{identity.id, 110, 130, 125}, 110, 0, 1, 0, {}, event_tag};
  assert(runtime.start_paused());
  if (mode == "forged") {
    auto second_forecast = forecast;
    second_forecast.id.sequence = 1;
    second_forecast.forecast_index = 1;
    auto second_request = request;
    second_request.release.id.sequence = 1;
    second_request.forecast_index = 1;
    assert(runtime.configure_release_forecasts({forecast, second_forecast},
                                               {{"a", "run", 110, 100, 20, 2, 2, 1}}));
    assert(runtime.release_workers());
    const auto result = runtime.dispatch_same_release_batch({{"svc", request}, {"svc", second_request}});
    assert(result.size() == 2 && result[0] == DispatchResult::Accepted && result[1] == DispatchResult::Accepted);
    assert(runtime.wait_idle(std::chrono::milliseconds{500}));
    assert(handled == 2 && runtime.counts().released == 2 && runtime.terminal_outcomes().size() == 2);
    assert(runtime.counts().mts_eq_temporal_uses == 0 && runtime.counts().mts_eq_temporal_commit_checks == 0);
    runtime.stop();
    return 0;
  }
  assert(runtime.configure_release_forecasts({forecast}, {{"a", "run", 110, 100, 20, 1, 1, 1}}));
  now = 110;
  assert(runtime.release_workers());
  const auto result = runtime.dispatch_same_release_batch(mode == "batch"
      ? std::vector<BatchDispatchItem>{{"svc", request}, {"svc", request}}
      : std::vector<BatchDispatchItem>{{"svc", request}});
  assert(result[0] == DispatchResult::Accepted);
  if (mode == "batch") assert(result.size() == 2 && result[1] == DispatchResult::DuplicateJob);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  const auto counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  assert(counts.released == 1 && handled == 1 && terminals.size() == 1);
  assert(terminals[0].id.task_id == "a" && terminals[0].id.run_id == "run" &&
         terminals[0].id.sequence == 0 &&
         terminals[0].status == zonalsdv::common::TerminalStatus::CompletedOnTime &&
         !terminals[0].reason && terminals[0].terminal_ns == 110 &&
         terminals[0].result_delivery_ns == 110);
  if (mode == "legacy") assert(counts.mts_eq_temporal_uses == 0 && counts.mts_eq_temporal_commit_checks == 0);
  else assert(counts.mts_eq_temporal_uses == 1 && counts.mts_eq_temporal_commit_reuses == 1);
  runtime.stop();
}
