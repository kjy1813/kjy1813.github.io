#include "sdv/runtime.hpp"

#include <cassert>
#include <memory>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static bool forecast(VehicleServiceFramework& runtime, const ReleaseForecast& value) {
    return runtime.forecast_timestamp_trusted_locked(value);
  }
  static bool request(VehicleServiceFramework& runtime, const RuntimeRequest& value,
                      const ReleaseForecast& forecast) {
    return runtime.request_timestamp_trusted_locked(value, forecast);
  }
  static bool metadata(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.forecast_timestamps_trusted_;
  }
  static DispatchResult enqueue(VehicleServiceFramework& runtime, RuntimeRequest value) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.dispatch_locked("svc", std::move(value), 10);
  }
  static bool queue_trusted(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return !runtime.queue_.empty() && runtime.queue_.front().timestamp_trusted;
  }
};
}

int main() {
  RuntimeOptions options;
  options.monotonic_clock = [] { return std::uint64_t{10}; };
  VehicleServiceFramework runtime(options);
  VehicleServiceFramework other(options);
  const TimestampOffsets offsets{-9, -9, 90, 20, -9, 90, -9};
  const auto issued = runtime.issue_timestamp_capability(offsets);
  assert(issued);
  const auto tag = std::make_shared<const TimestampCapability>(*issued);
  ReleaseForecast forecast{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000, tag};
  RuntimeRequest request{{{"a", 0, "run"}, 1, 100, 30}, 1, 0, 10, 0, {}, tag};
  assert(ForecastIndexTestAccess::forecast(runtime, forecast));
  assert(ForecastIndexTestAccess::request(runtime, request, forecast));
  assert(!ForecastIndexTestAccess::forecast(other, forecast));
  assert(!ForecastIndexTestAccess::request(other, request, forecast));
  auto altered = request;
  ++altered.actual_release_ns;
  assert(!ForecastIndexTestAccess::request(runtime, altered, forecast));
  altered = request; ++altered.release.release_ns;
  assert(!ForecastIndexTestAccess::request(runtime, altered, forecast));
  altered = request; ++altered.release.deadline_ns;
  assert(!ForecastIndexTestAccess::request(runtime, altered, forecast));
  altered = request; altered.release.ttl_expiry_ns.reset();
  assert(!ForecastIndexTestAccess::request(runtime, altered, forecast));
  auto altered_forecast = forecast;
  altered_forecast.observed_at_ns = 2;
  assert(!ForecastIndexTestAccess::forecast(runtime, altered_forecast));
  altered_forecast = forecast; ++altered_forecast.release_ns;
  assert(!ForecastIndexTestAccess::forecast(runtime, altered_forecast));
  altered_forecast = forecast; ++altered_forecast.deadline_ns;
  assert(!ForecastIndexTestAccess::forecast(runtime, altered_forecast));
  request.timestamp_capability.reset();
  assert(!ForecastIndexTestAccess::request(runtime, request, forecast));
  forecast.timestamp_capability.reset();
  assert(!ForecastIndexTestAccess::forecast(runtime, forecast));
  assert(runtime.register_service("svc", [](const RuntimeRequest&) {}));
  assert(runtime.start());
  assert(runtime.dispatch("svc", request) == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  runtime.stop();
  forecast.timestamp_capability = tag;
  assert(!ForecastIndexTestAccess::forecast(runtime, forecast));

  std::uint64_t now = 10;
  RuntimeOptions pcas;
  pcas.queue_capacity = 2;
  pcas.policy = SchedulingPolicy::Pcas;
  pcas.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  pcas.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  pcas.monotonic_clock = [&now] { return now; };
  VehicleServiceFramework configured(pcas);
  const auto configured_tag = configured.issue_timestamp_capability(offsets);
  assert(configured_tag);
  forecast.timestamp_capability = std::make_shared<const TimestampCapability>(*configured_tag);
  request.timestamp_capability = forecast.timestamp_capability;
  assert(configured.register_service("svc", [](const RuntimeRequest&) {}));
  assert(configured.start_paused());
  assert(configured.configure_release_forecasts({forecast}));
  assert(ForecastIndexTestAccess::metadata(configured));
  assert(ForecastIndexTestAccess::enqueue(configured, request) == DispatchResult::Accepted);
  assert(ForecastIndexTestAccess::queue_trusted(configured));
  now = 0;
  assert(!configured.issue_timestamp_capability(offsets));
  assert(!ForecastIndexTestAccess::metadata(configured));
  assert(!ForecastIndexTestAccess::queue_trusted(configured));
  assert(!ForecastIndexTestAccess::request(configured, request, forecast));
  assert(configured.counts().mts_eq_temporal_uses == 0);
  configured.stop();

  now = 10;
  VehicleServiceFramework legacy(pcas);
  assert(legacy.register_service("svc", [](const RuntimeRequest&) {}));
  assert(legacy.start_paused());
  forecast.timestamp_capability.reset();
  request.timestamp_capability.reset();
  assert(legacy.configure_release_forecasts({forecast}));
  assert(!ForecastIndexTestAccess::metadata(legacy));
  assert(ForecastIndexTestAccess::enqueue(legacy, request) == DispatchResult::Accepted);
  assert(!ForecastIndexTestAccess::queue_trusted(legacy));
  legacy.stop();

  VehicleServiceFramework foreign(pcas);
  assert(foreign.register_service("svc", [](const RuntimeRequest&) {}));
  assert(foreign.start_paused());
  forecast.timestamp_capability = tag;
  assert(foreign.configure_release_forecasts({forecast}));
  assert(!ForecastIndexTestAccess::metadata(foreign));
  request.timestamp_capability = tag;
  assert(ForecastIndexTestAccess::enqueue(foreign, request) == DispatchResult::Accepted);
  assert(!ForecastIndexTestAccess::queue_trusted(foreign));
  foreign.stop();

  VehicleServiceFramework tampered(pcas);
  const auto tampered_tag = tampered.issue_timestamp_capability(offsets);
  assert(tampered_tag);
  forecast.timestamp_capability = std::make_shared<const TimestampCapability>(*tampered_tag);
  request.timestamp_capability = forecast.timestamp_capability;
  request.release.ttl_expiry_ns = 31;
  assert(tampered.register_service("svc", [](const RuntimeRequest&) {}));
  assert(tampered.start_paused());
  assert(tampered.configure_release_forecasts({forecast}));
  assert(ForecastIndexTestAccess::enqueue(tampered, request) == DispatchResult::Accepted);
  assert(!ForecastIndexTestAccess::queue_trusted(tampered));
  tampered.stop();
}
