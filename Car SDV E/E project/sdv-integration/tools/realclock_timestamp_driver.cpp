#include "sdv/runtime.hpp"

#include <atomic>
#include <chrono>
#include <ctime>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

using namespace zonalsdv::sdv;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

int run(std::string_view level, std::string_view mode) {
  require(level == "l0" || level == "l3", "invalid level");
  require(mode == "tagged" || mode == "untagged", "invalid mode");
  constexpr std::size_t job_count = 6;
  constexpr std::int64_t release_offset = 50'000'000;
  constexpr std::int64_t deadline_offset = 250'000'000;
  constexpr std::uint64_t estimated_cost = 1'000'000;
  RuntimeOptions options;
  options.queue_capacity = job_count;
  options.policy = SchedulingPolicy::Pcas;
  options.pcas = PcasOptions{ReleaseAwareOptions{300'000'000, 100'000'000, 1, 100'000'000}, 3, 1'000'000'000};
  options.mts_eq_level = level == "l0" ? MtsEqLevel::Reference : MtsEqLevel::CertifiedBoundary;
  options.tracing_enabled = true;
  VehicleServiceFramework runtime(options);
  std::atomic<std::uint64_t> checksum{0};
  require(runtime.register_service("svc", [&](const RuntimeRequest& request) {
    checksum.fetch_add(deterministic_cpu_work(30'000, request.release.id.sequence + 1));
  }), "register failed");
  require(runtime.start_paused(), "start failed");
  const auto origin = runtime.issue_timestamp_origin();
  require(origin.has_value(), "origin failed");
  std::vector<TimestampPlan> plans;
  std::vector<ReleaseForecast> forecasts;
  plans.reserve(job_count);
  forecasts.reserve(job_count);
  for (std::size_t index = 0; index < job_count; ++index) {
    const auto plan = runtime.issue_timestamp_plan(*origin, {release_offset, deadline_offset, std::nullopt},
                                                   {{"a", index, "run"}, index});
    require(plan.has_value(), "plan failed");
    plans.push_back(*plan);
    const auto& values = plan->forecast().values();
    auto tag = std::make_shared<const TimestampCapability>(plan->forecast());
    if (mode == "untagged") tag.reset();
    forecasts.push_back({values.forecast_release_ns, values.forecast_deadline_ns, estimated_cost,
                         index, {"a", index, "run"}, values.forecast_observed_at_ns, 1000, tag});
  }
  const auto release = forecasts.front().release_ns;
  for (const auto& forecast : forecasts) {
    require(forecast.release_ns == release && forecast.deadline_ns == release + 200'000'000 &&
            forecast.observed_at_ns == forecasts.front().observed_at_ns, "schedule mismatch");
  }
  require(runtime.configure_release_forecasts(forecasts,
      {{"a", "run", release, 300'000'000, 200'000'000, job_count, job_count, estimated_cost}}),
      "forecast configuration failed");
  require(runtime.release_workers(), "worker release failed");
  for (;;) {
    const auto sample = monotonic_now_ns();
    require(sample != 0, "release clock failed");
    if (sample >= release) break;
    std::this_thread::sleep_for(std::chrono::microseconds{50});
  }
  const auto wall_start = monotonic_now_ns();
  const auto cpu_start = std::clock();
  require(wall_start != 0 && cpu_start != static_cast<std::clock_t>(-1), "measurement clock failed");
  std::vector<BatchDispatchItem> batch;
  batch.reserve(job_count);
  for (std::size_t index = 0; index < job_count; ++index) {
    const auto event = runtime.issue_timestamp_event(plans[index]);
    require(event.has_value(), "event failed");
    const auto& values = event->values();
    require(values.release_ns == forecasts[index].release_ns &&
            values.forecast_deadline_ns == forecasts[index].deadline_ns &&
            values.forecast_observed_at_ns == forecasts[index].observed_at_ns &&
            values.actual_release_ns >= values.release_ns, "event schedule mismatch");
    std::cout << "event=" << index << ',' << values.release_ns << ',' << values.actual_release_ns
              << ',' << values.deadline_ns << ',' << *values.forecast_observed_at_ns << '\n';
    auto tag = std::make_shared<const TimestampCapability>(*event);
    if (mode == "untagged") tag.reset();
    RuntimeRequest request{{forecasts[index].id, values.release_ns, values.deadline_ns,
                            values.ttl_expiry_ns}, values.actual_release_ns, 0,
                           estimated_cost, index, {}, tag};
    batch.push_back({"svc", std::move(request)});
  }
  const auto admissions = runtime.dispatch_same_release_batch(std::move(batch));
  require(admissions.size() == job_count, "admission count failed");
  for (const auto result : admissions) require(result == DispatchResult::Accepted, "admission failed");
  require(runtime.wait_idle(std::chrono::milliseconds{2000}), "drain failed");
  const auto wall_end = monotonic_now_ns();
  const auto cpu_end = std::clock();
  require(wall_end >= wall_start && cpu_end != static_cast<std::clock_t>(-1) && cpu_end >= cpu_start,
          "measurement clock failed");
  runtime.stop();
  const auto counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  const auto decisions = runtime.dispatch_telemetry_snapshot();
  require(terminals.size() == job_count && counts.released == job_count && !counts.clock_failed &&
          !counts.worker_allocation_failed && counts.unfinished_after_drain == 0 && counts.handler_failures == 0 &&
          counts.trace_dropped == 0 && counts.dispatch_telemetry_dropped == 0 &&
          counts.no_ready_idle_telemetry_dropped == 0 && counts.no_ready_idle_clock_unavailable == 0 &&
          counts.dispatch_clock_unavailable == 0, "terminal or telemetry gate failed");
  std::set<std::uint64_t> terminal_ids;
  for (const auto& terminal : terminals) {
    require(terminal.id.task_id == "a" && terminal.id.run_id == "run" &&
            terminal.id.sequence < job_count && terminal_ids.insert(terminal.id.sequence).second,
            "terminal identity failed");
  }
  std::cout << "level=" << level << "\nmode=" << mode << "\noffered=" << job_count
            << "\ncompleted=" << counts.completed_on_time << "\nlate=" << counts.late
            << "\nmisses=" << counts.deadline_miss_count << "\ndropped=" << counts.dropped
            << "\nexpired_before=" << counts.expired_before_work
            << "\nexpired_after=" << counts.expired_after_work
            << "\ntemporal_builds=" << counts.mts_eq_temporal_builds
            << "\ntemporal_uses=" << counts.mts_eq_temporal_uses
            << "\ntemporal_reuse_hits=" << counts.mts_eq_temporal_reuse_hits
            << "\ntemporal_invalidations=" << counts.mts_eq_temporal_invalidations
            << "\ncommit_checks=" << counts.mts_eq_temporal_commit_checks
            << "\ncommit_reuses=" << counts.mts_eq_temporal_commit_reuses
            << "\ncommit_fallbacks=" << counts.mts_eq_temporal_commit_fallbacks
            << "\ntrace_dropped=" << counts.trace_dropped
            << "\ndecision_dropped=" << counts.dispatch_telemetry_dropped
            << "\nno_ready_dropped=" << counts.no_ready_idle_telemetry_dropped
            << "\nno_ready_clock_unavailable=" << counts.no_ready_idle_clock_unavailable
            << "\ndispatch_clock_unavailable=" << counts.dispatch_clock_unavailable
            << "\nworker_allocation_failed=" << counts.worker_allocation_failed
            << "\nunfinished=" << counts.unfinished_after_drain
            << "\nhandler_failures=" << counts.handler_failures
            << "\nfresh_valid=" << counts.result_fresh_valid
            << "\nfresh_stale=" << counts.result_fresh_stale
            << "\nfresh_unknown=" << counts.result_fresh_unknown
            << "\nwall_ns=" << wall_end - wall_start
            << "\nprocess_cpu_ticks=" << cpu_end - cpu_start << "\ncpu_ticks_per_second=" << CLOCKS_PER_SEC
            << "\nchecksum=" << checksum.load() << '\n';
  for (const auto& terminal : terminals) {
    std::cout << "terminal=" << terminal.id.sequence << ',' << static_cast<int>(terminal.status)
              << ',' << (terminal.reason ? static_cast<int>(*terminal.reason) : -1)
              << ',' << terminal.terminal_ns << ',' << terminal.work_completion_ns.value_or(0)
              << ',' << terminal.result_delivery_ns.value_or(0) << '\n';
  }
  for (const auto& event : runtime.trace_snapshot()) {
    std::cout << "trace=" << event.id.sequence << ',' << static_cast<int>(event.stage) << ','
              << event.timestamp_ns << ',';
    if (event.thread_cpu_timestamp_ns) std::cout << *event.thread_cpu_timestamp_ns;
    std::cout << '\n';
  }
  for (const auto& decision : decisions) {
    if (decision.decision_started_ns && decision.decision_completed_ns) {
      std::cout << "decision_ns=" << *decision.decision_completed_ns - *decision.decision_started_ns << '\n';
    }
  }
  return 0;
}
}

int main(int argc, char** argv) {
  try {
    require(argc == 3, "usage: realclock_timestamp_driver l0|l3 tagged|untagged");
    return run(argv[1], argv[2]);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
