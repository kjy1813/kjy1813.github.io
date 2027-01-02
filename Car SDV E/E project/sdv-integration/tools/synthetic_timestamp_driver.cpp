#include "sdv/runtime.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

using namespace zonalsdv::sdv;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

std::shared_ptr<const TimestampCapability> issue(VehicleServiceFramework& runtime,
                                                 const TimestampOffsets& offsets) {
  const auto capability = runtime.issue_timestamp_capability(offsets);
  require(capability.has_value(), "timestamp issuance failed");
  return std::make_shared<const TimestampCapability>(*capability);
}

int run(std::string_view mode) {
  require(mode == "valid" || mode == "untagged" || mode == "altered" ||
              mode == "foreign" || mode == "stale" || mode == "freshness",
          "unknown mode");
  std::atomic<std::uint64_t> clock{1000};
  RuntimeOptions options;
  options.queue_capacity = 1;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  options.tracing_enabled = true;
  options.monotonic_clock = [&clock] { return clock.load(); };
  VehicleServiceFramework runtime(options);
  VehicleServiceFramework other(options);
  std::atomic<unsigned> handled{0};
  require(runtime.register_service("svc", [&handled](const RuntimeRequest&) { ++handled; }),
          "service registration failed");

  const TimestampOffsets origin_offsets{0, 0, 0, 0, 0, 0, 0};
  const auto origin = issue(runtime, origin_offsets)->values().release_ns;
  const TimestampOffsets underflow{-1001, 0, 0, 0, 0, 0, 0};
  require(!runtime.issue_timestamp_capability(underflow), "underflow was accepted");
  const auto stale_origin = runtime.issue_timestamp_origin();
  require(stale_origin.has_value(), "stale origin failed");
  const auto stale_plan = runtime.issue_timestamp_plan(*stale_origin, {0, 100, 90}, {{"a", 0, "run"}, 0});
  require(stale_plan.has_value(), "stale plan failed");
  const auto stale_event = mode == "stale" ? runtime.issue_timestamp_event(*stale_plan)
                                            : std::optional<TimestampCapability>{};
  if (mode == "stale") require(stale_event.has_value(), "stale event failed");
  if (mode == "stale") {
    require(runtime.start_paused(), "first start failed");
    runtime.stop();
  }
  const auto new_origin = mode == "stale" ? runtime.issue_timestamp_origin() : stale_origin;
  require(new_origin.has_value(), "origin failed");
  const auto plan = mode == "stale" ? runtime.issue_timestamp_plan(*new_origin, {0, 100, 90}, {{"a", 0, "run"}, 0}) : stale_plan;
  require(plan.has_value(), "plan failed");
  const auto forecast_tag = std::make_shared<const TimestampCapability>(plan->forecast());
  const auto& planned = forecast_tag->values();
  require(planned.release_ns == origin && planned.forecast_release_ns == origin &&
              planned.deadline_ns - origin == 100 &&
              *planned.ttl_expiry_ns - origin == 90,
          "origin-derived schedule mismatch");
  ReleaseForecast forecast{planned.forecast_release_ns, planned.forecast_deadline_ns,
                           10, 0, {"a", 0, "run"}, planned.forecast_observed_at_ns,
                           1000, forecast_tag};
  require(runtime.start_paused(), "start failed");
  require(runtime.configure_release_forecasts(
              {forecast}, {{"a", "run", planned.release_ns, 100, 100, 1, 1, 10}}),
          "forecast configuration failed");
  require(runtime.release_workers(), "worker release failed");

  clock.store(origin + 5);
  const TimestampOffsets at_event{-5, 0, 95, 85, -5, 95, -5};
  const auto issued_event = runtime.issue_timestamp_event(*plan);
  require(issued_event.has_value(), "event failed");
  const auto event_tag = std::make_shared<const TimestampCapability>(*issued_event);
  const auto& event = event_tag->values();
  require(event.release_ns == planned.release_ns && event.deadline_ns == planned.deadline_ns &&
              event.ttl_expiry_ns == planned.ttl_expiry_ns &&
              event.actual_release_ns == origin + 5 &&
              event.actual_release_ns - origin == 5,
          "event and origin-derived schedule mismatch");
  auto request_tag = event_tag;
  if (mode == "untagged") request_tag.reset();
  if (mode == "foreign") request_tag = issue(other, at_event);
  if (mode == "stale") request_tag = std::make_shared<const TimestampCapability>(*stale_event);
  RuntimeRequest request{{forecast.id, event.release_ns, event.deadline_ns, event.ttl_expiry_ns},
                         event.actual_release_ns, 0, 10, 0, {}, request_tag};
  if (mode == "altered") ++*request.release.ttl_expiry_ns;
  if (mode == "freshness") {
    request.result_freshness = ResultFreshnessSpec{
        {"source", "signal", 0, origin, "local"}, "local", 10, 0, 0};
  }
  const auto admitted = runtime.dispatch_same_release_batch({{"svc", request}});
  require(admitted.size() == 1 && admitted[0] == DispatchResult::Accepted, "admission failed");
  require(runtime.wait_idle(std::chrono::milliseconds{1000}), "worker did not drain");
  const auto counts = runtime.counts();
  const auto trace = runtime.trace_snapshot();
  require(!trace.empty() && trace.front().stage == TraceStage::Enqueued &&
              trace.front().timestamp_ns == event.actual_release_ns,
          "admission sample differs from issued event sample");
  require(handled == 1 && counts.completed_on_time == 1, "unexpected terminal outcome");
  if (mode == "valid") {
    require(counts.mts_eq_temporal_uses == 1 && counts.mts_eq_temporal_commit_reuses == 1,
            "valid capability did not activate and commit L3");
  } else {
    require(counts.mts_eq_temporal_uses == 0 && counts.mts_eq_temporal_commit_checks == 0,
            "untrusted input activated temporal L3");
  }
  if (mode == "freshness") {
    require(runtime.freshness_checks_snapshot().size() == 1 && counts.result_fresh_valid == 1,
            "freshness fallback was not evaluated");
  }
  std::cout << "mode=" << mode << " origin=" << origin
            << " actual_event=" << event.actual_release_ns
            << " admission=" << trace.front().timestamp_ns
            << " temporal_uses=" << counts.mts_eq_temporal_uses
            << " commit_reuses=" << counts.mts_eq_temporal_commit_reuses
            << " handled=" << handled.load() << " completed=" << counts.completed_on_time
            << " logical_clock_only=1\n";
  runtime.stop();
  return 0;
}
}

int main(int argc, char** argv) {
  try {
    require(argc == 2, "usage: synthetic_timestamp_driver valid|untagged|altered|foreign|stale|freshness");
    return run(argv[1]);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
