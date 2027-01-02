#include "sdv/runtime.hpp"

#include <cassert>
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <type_traits>
#include <thread>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static bool trusted(VehicleServiceFramework& runtime, const RuntimeRequest& request,
                      const ReleaseForecast& forecast) {
    return runtime.request_timestamp_trusted_locked(request, forecast);
  }
};
}

int main() {
  static_assert(!std::is_default_constructible_v<TimestampOrigin>);
  static_assert(!std::is_default_constructible_v<TimestampPlan>);
  std::uint64_t now = 100;
  RuntimeOptions options;
  options.monotonic_clock = [&now] { return now; };
  VehicleServiceFramework runtime(options);
  VehicleServiceFramework other(options);
  const auto origin = runtime.issue_timestamp_origin();
  assert(origin);
  const TimestampPlanOffsets offsets{10, 30, 25};
  const TimestampJobIdentity job{{"a", 0, "run"}, 0};
  const auto plan = runtime.issue_timestamp_plan(*origin, offsets, job);
  assert(plan);
  const auto forecast = plan->forecast();
  assert(forecast.values().release_ns == 110);
  assert(forecast.values().deadline_ns == 130);
  assert(forecast.values().ttl_expiry_ns == 125);
  assert(forecast.values().forecast_observed_at_ns == 100);
  assert(!other.issue_timestamp_plan(*origin, offsets, job));
  assert(!other.issue_timestamp_event(*plan));
  const auto forecast_ptr = std::make_shared<const TimestampCapability>(forecast);
  ReleaseForecast offered{110, 130, 1, 0, {"a", 0, "run"}, 100, 1000, forecast_ptr};
  RuntimeRequest request{{offered.id, 110, 130, 125}, 100, 0, 1, 0, {}, forecast_ptr};
  assert(!ForecastIndexTestAccess::trusted(runtime, request, offered));
  now = 113;
  const auto event = runtime.issue_timestamp_event(*plan);
  assert(event && event->values().actual_release_ns == 113);
  assert(event->values().release_ns == forecast.values().release_ns);
  assert(event->values().forecast_deadline_ns == forecast.values().forecast_deadline_ns);
  assert(event->values().forecast_observed_at_ns == forecast.values().forecast_observed_at_ns);
  request.actual_release_ns = event->values().actual_release_ns;
  request.timestamp_capability = std::make_shared<const TimestampCapability>(*event);
  assert(ForecastIndexTestAccess::trusted(runtime, request, offered));
  const auto other_plan = runtime.issue_timestamp_plan(*origin, offsets, {{"b", 0, "run"}, 1});
  assert(other_plan);
  offered.timestamp_capability = std::make_shared<const TimestampCapability>(other_plan->forecast());
  assert(!ForecastIndexTestAccess::trusted(runtime, request, offered));
  ++request.actual_release_ns;
  offered.timestamp_capability = forecast_ptr;
  assert(!ForecastIndexTestAccess::trusted(runtime, request, offered));
  assert(!runtime.issue_timestamp_event(*plan));
  const auto concurrent = runtime.issue_timestamp_plan(*origin, offsets, {{"c", 0, "run"}, 2});
  assert(concurrent);
  std::atomic<unsigned> successes{0};
  auto sample = [&] { if (runtime.issue_timestamp_event(*concurrent)) ++successes; };
  std::thread first(sample);
  std::thread second(sample);
  first.join();
  second.join();
  assert(successes == 1);
  assert(!runtime.issue_timestamp_plan(*origin, TimestampPlanOffsets{-1, 30, 25}, job));
  assert(!runtime.issue_timestamp_plan(*origin, TimestampPlanOffsets{10, 9, 25}, job));
  assert(!runtime.issue_timestamp_plan(*origin, TimestampPlanOffsets{10, 30, 9}, job));
  const TimestampPlanOffsets overflow{std::numeric_limits<std::int64_t>::max(),
                                     std::numeric_limits<std::int64_t>::max(), std::nullopt};
  now = std::numeric_limits<std::uint64_t>::max() - 1;
  const auto late_origin = runtime.issue_timestamp_origin();
  assert(late_origin && !runtime.issue_timestamp_plan(*late_origin, overflow, job));
  now = 1;
  const auto unconsumed = runtime.issue_timestamp_plan(*late_origin,
      TimestampPlanOffsets{0, 1, std::nullopt}, {{"d", 0, "run"}, 3});
  assert(unconsumed);
  assert(!runtime.issue_timestamp_event(*unconsumed));
  assert(runtime.counts().clock_failed);
  assert(!runtime.issue_timestamp_plan(*origin, offsets, job));
  now = 100;
  VehicleServiceFramework restarted(options);
  const auto old_origin = restarted.issue_timestamp_origin();
  assert(old_origin);
  const auto old_plan = restarted.issue_timestamp_plan(*old_origin, offsets, job);
  assert(old_plan);
  assert(restarted.register_service("svc", [](const RuntimeRequest&) {}));
  assert(restarted.start_paused());
  restarted.stop();
  assert(!restarted.issue_timestamp_event(*old_plan));
  assert(!restarted.issue_timestamp_plan(*old_origin, offsets, job));
}
