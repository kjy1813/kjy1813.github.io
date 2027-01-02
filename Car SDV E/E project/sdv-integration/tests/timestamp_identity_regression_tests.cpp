#include "sdv/runtime.hpp"

#include <cassert>
#include <memory>
#include <stdexcept>
#include <string_view>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static bool trusted(VehicleServiceFramework& runtime, const RuntimeRequest& request,
                      const ReleaseForecast& forecast) {
    return runtime.request_timestamp_trusted_locked(request, forecast);
  }
  static std::uint64_t sample(VehicleServiceFramework& runtime) { return runtime.current_time_ns(); }
};
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  if (mode == "issuerthrow") {
    TimestampIssuer issuer([]() -> std::uint64_t { throw std::runtime_error("clock"); });
    const auto result = issuer.issue_with_status({0, 0, 0, std::nullopt, 0, 0, std::nullopt});
    assert(result.status == TimestampIssueStatus::ClockFailure && !result.capability);
    return 0;
  }
  std::uint64_t now = 100;
  bool throws = false;
  RuntimeOptions options;
  options.monotonic_clock = [&now, &throws] {
    if (throws) throw std::runtime_error("clock");
    return now;
  };
  VehicleServiceFramework runtime(options);
  if (mode == "throw") {
    RuntimeOptions throwing;
    throwing.monotonic_clock = []() -> std::uint64_t { throw std::runtime_error("clock"); };
    VehicleServiceFramework failing(throwing);
    assert(!failing.issue_timestamp_origin());
    assert(failing.counts().clock_failed);
    return 0;
  }
  const auto origin = runtime.issue_timestamp_origin();
  assert(origin);
  const TimestampJobIdentity job{{"a", 0, "run"}, 0};
  if (mode == "invalidjob") {
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"", 0, "run"}, 0}));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"a", 0, ""}, 0}));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"a", 0, "bad/run"}, 0}));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"a", 0, std::string(129, 'a')}, 0}));
    assert(runtime.issue_timestamp_plan(*origin, {10, 30, 25}, job));
    assert(runtime.issue_timestamp_plan(*origin, {10, 30, 25}, {{"a", 0, std::string(128, 'a')}, 1}));
    return 0;
  }
  if (mode == "planclock") {
    throws = true;
    assert(ForecastIndexTestAccess::sample(runtime) == 0);
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 25}, job));
    assert(runtime.counts().clock_failed);
    return 0;
  }
  if (mode == "bounds") {
    assert(!runtime.issue_timestamp_plan(*origin, {10, 10, 20}, job));
    assert(!runtime.issue_timestamp_plan(*origin, {10, 30, 10}, job));
    return 0;
  }
  const auto plan = runtime.issue_timestamp_plan(*origin, {10, 30, 25}, job);
  assert(plan);
  if (mode == "early") {
    assert(!runtime.issue_timestamp_event(*plan));
    now = 110;
    assert(runtime.issue_timestamp_event(*plan));
    return 0;
  }
  now = 110;
  const auto event = runtime.issue_timestamp_event(*plan);
  assert(event);
  const auto forecast_tag = std::make_shared<const TimestampCapability>(plan->forecast());
  const auto event_tag = std::make_shared<const TimestampCapability>(*event);
  ReleaseForecast forecast{110, 130, 1, 0, {"a", 0, "run"}, 100, 1000, forecast_tag};
  RuntimeRequest request{{forecast.id, 110, 130, 125}, 110, 0, 1, 0, {}, event_tag};
  assert(ForecastIndexTestAccess::trusted(runtime, request, forecast));
  forecast.forecast_index = 1;
  request.forecast_index = 1;
  assert(!ForecastIndexTestAccess::trusted(runtime, request, forecast));
  forecast.forecast_index = 0;
  request.forecast_index = 0;
  assert(ForecastIndexTestAccess::trusted(runtime, request, forecast));
  forecast.id.run_id = "other";
  request.release.id.run_id = "other";
  assert(!ForecastIndexTestAccess::trusted(runtime, request, forecast));
  forecast.id.run_id = "run";
  request.release.id.run_id = "run";
  assert(ForecastIndexTestAccess::trusted(runtime, request, forecast));
  forecast.id = {"b", 0, "run"};
  forecast.forecast_index = 1;
  request.release.id = forecast.id;
  request.forecast_index = 1;
  assert(!ForecastIndexTestAccess::trusted(runtime, request, forecast));
}
