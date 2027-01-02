#include "sdv/runtime.hpp"

#include <cassert>
#include <memory>
#include <string_view>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static DispatchResult enqueue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.dispatch_locked("svc", std::move(request), 10);
  }
  static DispatchDecision decide(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.next_dispatch(10);
  }
  static void mutate_forecast(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    ++runtime.options_.release_forecasts[0].release_ns;
  }
  static void revoke(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.timestamp_issuer_.advance_epoch();
  }
  static void mutate_queue(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    ++*runtime.queue_.front().request.release.ttl_expiry_ns;
  }
  static void clear_queue_trust(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.queue_.front().timestamp_trusted = false;
  }
  static void add_freshness(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.queue_.front().request.result_freshness = ResultFreshnessSpec{
        {"source", "signal", 0, 1, "local"}, "local", 10, 0, 0};
  }
};
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  RuntimeOptions options;
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  std::uint64_t now = 1;
  options.monotonic_clock = [&now] { return now; };
  VehicleServiceFramework runtime(options);
  VehicleServiceFramework other(options);
  auto& issuer = mode == "foreign" ? other : runtime;
  const auto origin = issuer.issue_timestamp_origin();
  assert(origin);
  const auto plan = issuer.issue_timestamp_plan(*origin, {0, 99, 29}, {{"a", 0, "run"}, 0});
  assert(plan);
  const auto event = issuer.issue_timestamp_event(*plan);
  assert(event);
  auto forecast_tag = std::make_shared<const TimestampCapability>(plan->forecast());
  auto event_tag = std::make_shared<const TimestampCapability>(*event);
  ReleaseForecast forecast{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000, forecast_tag};
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 1, 0, 10, 0, {}, event_tag};
  if (mode == "untagged") request.timestamp_capability.reset();
  if (mode == "untagged_forecast") forecast.timestamp_capability.reset();
  if (mode == "modified") request.release.ttl_expiry_ns = 31;
  if (mode == "modified_release") ++request.release.release_ns;
  if (mode == "modified_actual") ++request.actual_release_ns;
  if (mode == "modified_deadline") ++request.release.deadline_ns;
  if (mode == "modified_forecast_release") ++forecast.release_ns;
  if (mode == "modified_forecast_deadline") ++forecast.deadline_ns;
  if (mode == "modified_observed") ++*forecast.observed_at_ns;
  assert(runtime.register_service("svc", [](const RuntimeRequest&) {}));
  assert(runtime.start_paused());
  auto forecasts = std::vector<ReleaseForecast>{forecast};
  auto descriptors = std::vector<PeriodicForecastDescriptor>{{"a", "run", 1, 100, 99, 1, 1, 10}};
  if (mode == "mixed_freshness") {
    auto second = forecast;
    second.id.task_id = "b";
    second.forecast_index = 1;
    const auto second_plan = runtime.issue_timestamp_plan(*origin, {0, 99, 29}, {{"b", 0, "run"}, 1});
    assert(second_plan);
    const auto second_event = runtime.issue_timestamp_event(*second_plan);
    assert(second_event);
    second.timestamp_capability = std::make_shared<const TimestampCapability>(second_plan->forecast());
    event_tag = std::make_shared<const TimestampCapability>(*second_event);
    forecasts.push_back(second);
    descriptors.push_back({"b", "run", 1, 100, 99, 1, 1, 10});
  }
  now = 10;
  assert(runtime.configure_release_forecasts(forecasts, descriptors));
  assert(ForecastIndexTestAccess::enqueue(runtime, request) == DispatchResult::Accepted);
  if (mode == "mixed_freshness") {
    auto second = request;
    second.release.id.task_id = "b";
    second.forecast_index = 1;
    second.timestamp_capability = event_tag;
    second.result_freshness = ResultFreshnessSpec{
        {"source", "signal", 0, 1, "local"}, "local", 10, 0, 0};
    assert(ForecastIndexTestAccess::enqueue(runtime, second) == DispatchResult::Accepted);
  }
  if (mode == "revoke_region" || mode == "mutate_region" ||
      mode == "mutate_queue_region" || mode == "clear_queue_trust" || mode == "freshness_region") {
    static_cast<void>(ForecastIndexTestAccess::decide(runtime));
    assert(runtime.counts().mts_eq_temporal_uses == 1);
  }
  if (mode == "stale" || mode == "revoke_region") ForecastIndexTestAccess::revoke(runtime);
  if (mode == "metadata" || mode == "mutate_region") ForecastIndexTestAccess::mutate_forecast(runtime);
  if (mode == "mutate_queue_region") ForecastIndexTestAccess::mutate_queue(runtime);
  if (mode == "clear_queue_trust") ForecastIndexTestAccess::clear_queue_trust(runtime);
  if (mode == "freshness_region") ForecastIndexTestAccess::add_freshness(runtime);
  const auto decision = ForecastIndexTestAccess::decide(runtime);
  assert(decision.pcas_action == PcasAction::EdfFastPath);
  const bool previously_used = mode == "valid" || mode == "revoke_region" || mode == "mutate_region" ||
                               mode == "mutate_queue_region" || mode == "clear_queue_trust" || mode == "freshness_region";
  assert(runtime.counts().mts_eq_temporal_uses == (previously_used ? 1U : 0U));
  if (previously_used && mode != "valid") {
    assert(runtime.counts().mts_eq_temporal_invalidations > 0);
  }
  runtime.stop();
}
