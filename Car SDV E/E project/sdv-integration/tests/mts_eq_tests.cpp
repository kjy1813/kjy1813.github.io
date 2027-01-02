#include "sdv/runtime.hpp"

#include <cassert>
#include <atomic>
#include <cstdint>
#include <chrono>
#include <limits>
#include <vector>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static void queue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    runtime.queue_.push_back({std::move(request), {}, runtime.queue_.size()});
  }
  static DispatchDecision decision(VehicleServiceFramework& runtime,
                                   std::uint64_t now) {
    return runtime.next_dispatch(now);
  }
  static void overrun(VehicleServiceFramework& runtime) {
    runtime.invalidate_pcas_acceleration_locked(
        VehicleServiceFramework::AccelerationException::Overrun);
  }
  static void mismatch(VehicleServiceFramework& runtime) {
    runtime.invalidate_pcas_acceleration_locked(
        VehicleServiceFramework::AccelerationException::Mismatch);
  }
  static void jitter(VehicleServiceFramework& runtime) {
    runtime.invalidate_pcas_acceleration_locked(
        VehicleServiceFramework::AccelerationException::Jitter);
  }
  static void failure(VehicleServiceFramework& runtime, std::size_t step) {
    runtime.optional_setup_failure_step_ = step;
  }
  static bool static_available(const VehicleServiceFramework& runtime) {
    return !runtime.static_forecast_latest_start_.empty();
  }
  static void observe(VehicleServiceFramework& runtime, std::uint64_t index) {
    runtime.observe_forecast_locked(index);
  }
  static std::optional<ReleaseForecast> query(VehicleServiceFramework& runtime,
                                               std::uint64_t now) {
    return runtime.most_constrained_forecast(now);
  }
};
}

bool same_decision(const DispatchDecision& left, const DispatchDecision& right) {
  return left.selected_index == right.selected_index && left.wake_ns == right.wake_ns &&
      left.forecasts_examined == right.forecasts_examined &&
      left.pcas_action == right.pcas_action &&
      left.pcas_fallback_reason == right.pcas_fallback_reason &&
      left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
      left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
      left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
      left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
      left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
      left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
      left.pcas_prediction_steps == right.pcas_prediction_steps &&
      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget &&
      left.pcas_work.recorded == right.pcas_work.recorded;
}

int main() {
  const std::vector<DispatchCandidate> candidates{
      {1, 80, 10, 0, 1, 0}, {1, 70, 10, 1, 1, 1}};
  const std::vector<ReleaseForecast> forecasts{};
  const PcasOptions options{ReleaseAwareOptions{20, 2, 1, 10}, 3, 100};
  const auto reference = select_pcas(11, candidates, forecasts, options);
  const auto certified = mts_eq::select_boundary(11, candidates, forecasts, options);
  assert(certified.has_value());
  assert(same_decision(*certified, reference));
  const auto fast = mts_eq::select_boundary(10, candidates, forecasts, options);
  assert(fast && same_decision(*fast, select_pcas(10, candidates, forecasts, options)));

  for (std::uint64_t now = 1; now <= 15; ++now) {
    for (std::uint64_t first = 0; first <= 4; ++first) {
      for (std::uint64_t second = 0; second <= 4; ++second) {
        auto sample = candidates;
        sample[0].deferred_since_ns = first;
        sample[1].deferred_since_ns = second;
        const auto result = mts_eq::select_boundary(now, sample, forecasts, options);
        if (result) assert(same_decision(*result, select_pcas(now, sample, forecasts, options)));
      }
    }
  }
  auto zero_cost = candidates;
  zero_cost[0].estimated_cost_ns = 0;
  assert(!mts_eq::select_boundary(11, zero_cost, forecasts, options));
  auto disabled = options;
  disabled.intervention = PolicyIntervention::PcasNoCounterfactual;
  assert(!mts_eq::select_boundary(11, candidates, forecasts, disabled));
  auto overflow = candidates;
  overflow[0].deferred_since_ns = std::numeric_limits<std::uint64_t>::max() - 1;
  overflow[1].deferred_since_ns = std::numeric_limits<std::uint64_t>::max() - 1;
  const auto max = std::numeric_limits<std::uint64_t>::max();
  const auto saturated = mts_eq::select_boundary(max, overflow, forecasts, options);
  assert(saturated && same_decision(*saturated, select_pcas(max, overflow, forecasts, options)));

  RuntimeOptions runtime_options;
  runtime_options.policy = SchedulingPolicy::Pcas;
  runtime_options.pcas = options;
  VehicleServiceFramework baseline(runtime_options);
  runtime_options.mts_eq_boundary = true;
  VehicleServiceFramework accelerated(runtime_options);
  RuntimeRequest request{{{"job", 0, "run"}, 1, 80, std::nullopt}, 1, 0, 10, 0};
  ForecastIndexTestAccess::queue(baseline, request);
  ForecastIndexTestAccess::queue(accelerated, request);
  assert(same_decision(ForecastIndexTestAccess::decision(baseline, 11),
                       ForecastIndexTestAccess::decision(accelerated, 11)));
  assert(accelerated.counts().mts_eq_boundary_hits == 1);

  RuntimeOptions no_descriptors;
  no_descriptors.policy = SchedulingPolicy::Pcas;
  no_descriptors.pcas = options;
  no_descriptors.release_forecasts = {{100, 160, 10, 1, {"future", 0, "run"}, 1, 1000}};
  no_descriptors.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  VehicleServiceFramework fallback_runtime(no_descriptors);
  ForecastIndexTestAccess::queue(fallback_runtime, request);
  const auto fallback_decision = ForecastIndexTestAccess::decision(fallback_runtime, 11);
  assert(fallback_decision.pcas_action == PcasAction::ForcedDefer);
  assert(fallback_runtime.counts().mts_eq_boundary_hits == 0);

  RuntimeOptions recovery_options;
  recovery_options.policy = SchedulingPolicy::Pcas;
  recovery_options.pcas = PcasOptions{ReleaseAwareOptions{200, 5, 1, 100}, 3, 1000};
  recovery_options.release_forecasts = {
      {100, 150, 5, 0, {"a", 0, "run"}, 1, 1000},
      {200, 250, 5, 1, {"a", 1, "run"}, 1, 1000}};
  recovery_options.periodic_forecast_descriptors = {
      {"a", "run", 100, 100, 50, 1, 2, 5}};
  recovery_options.mts_eq_level = MtsEqLevel::Incremental;
  recovery_options.mts_eq_auto_recovery = true;
  VehicleServiceFramework recovered(recovery_options);
  auto reference_options = recovery_options;
  reference_options.mts_eq_level = MtsEqLevel::Reference;
  VehicleServiceFramework recovery_reference(reference_options);
  ForecastIndexTestAccess::observe(recovered, 0);
  ForecastIndexTestAccess::observe(recovery_reference, 0);
  ForecastIndexTestAccess::overrun(recovered);
  assert(ForecastIndexTestAccess::static_available(recovered));
  const auto next = ForecastIndexTestAccess::query(recovered, 50);
  assert(next && next->forecast_index == 1);
  const auto reference_next = ForecastIndexTestAccess::query(recovery_reference, 50);
  assert(reference_next && next->forecast_index == reference_next->forecast_index);
  assert(recovered.counts().mts_eq_recoveries == 1);
  assert(recovered.counts().incremental_index_queries > 0);
  ForecastIndexTestAccess::mismatch(recovered);
  assert(!ForecastIndexTestAccess::static_available(recovered));
  const auto after_mismatch = ForecastIndexTestAccess::query(recovered, 51);
  assert(after_mismatch && after_mismatch->forecast_index == 1);
  assert(recovered.counts().mts_eq_recoveries == 1);
  ForecastIndexTestAccess::observe(recovered, 1);
  ForecastIndexTestAccess::observe(recovery_reference, 1);
  assert(!ForecastIndexTestAccess::query(recovered, 52));
  assert(!ForecastIndexTestAccess::query(recovery_reference, 52));

  VehicleServiceFramework unavailable(recovery_options);
  ForecastIndexTestAccess::overrun(unavailable);
  ForecastIndexTestAccess::failure(unavailable, 1);
  const auto fallback = ForecastIndexTestAccess::query(unavailable, 50);
  assert(fallback && fallback->forecast_index == 0);
  assert(unavailable.counts().mts_eq_recoveries == 0);

  auto pruned_options = recovery_options;
  pruned_options.pcas->release_aware.release_jitter_ns = 100;
  VehicleServiceFramework pruned(pruned_options);
  assert(ForecastIndexTestAccess::query(pruned, 145)->forecast_index == 1);
  ForecastIndexTestAccess::overrun(pruned);
  assert(ForecastIndexTestAccess::query(pruned, 146)->forecast_index == 1);
  assert(pruned.counts().mts_eq_recoveries == 1);

  VehicleServiceFramework delayed(recovery_options);
  ForecastIndexTestAccess::observe(delayed, 0);
  ForecastIndexTestAccess::jitter(delayed);
  assert(ForecastIndexTestAccess::query(delayed, 106)->forecast_index == 1);
  assert(delayed.counts().mts_eq_recoveries == 1);
  ForecastIndexTestAccess::failure(unavailable, 0);
  assert(ForecastIndexTestAccess::query(unavailable, 106)->forecast_index == 1);
  assert(unavailable.counts().mts_eq_recoveries == 0);

  const auto run_trace = [](MtsEqLevel level, bool observe_cpu) {
    RuntimeOptions options;
    options.policy = SchedulingPolicy::Pcas;
    options.pcas = PcasOptions{ReleaseAwareOptions{20, 10, 0, 10}, 3, 100};
    options.release_forecasts = {{1, 80, 10, 0, {"job", 0, "run"}, 1, 1000}};
    options.periodic_forecast_descriptors = {{"job", "run", 1, 20, 79, 1, 1, 10}};
    options.mts_eq_level = level;
    options.tracing_enabled = true;
    options.mts_eq_dual_observation = observe_cpu;
    options.monotonic_clock = [] { return std::uint64_t{5}; };
    options.thread_cpu_clock = [] { return std::optional<std::uint64_t>{13}; };
    VehicleServiceFramework runtime(options);
    assert(runtime.register_service("svc", [](const RuntimeRequest&) {}));
    assert(runtime.start());
    RuntimeRequest request{{{"job", 0, "run"}, 1, 80, std::nullopt}, 1, 0, 10, 0};
    const auto result = runtime.dispatch_same_release_batch({{"svc", request}});
    assert(result.size() == 1 && result[0] == DispatchResult::Accepted);
    assert(runtime.wait_idle(std::chrono::milliseconds{500}));
    runtime.stop();
    return runtime.trace_snapshot();
  };
  const auto reference_trace = run_trace(MtsEqLevel::Reference, true);
  const auto static_trace = run_trace(MtsEqLevel::Static, true);
  const auto incremental_trace = run_trace(MtsEqLevel::Incremental, true);
  const auto certified_trace = run_trace(MtsEqLevel::CertifiedBoundary, true);
  const auto no_cpu_trace = run_trace(MtsEqLevel::CertifiedBoundary, false);
  assert(reference_trace.size() == certified_trace.size());
  assert(reference_trace.size() == static_trace.size());
  assert(reference_trace.size() == incremental_trace.size());
  assert(reference_trace.size() == no_cpu_trace.size());
  for (std::size_t index = 0; index < reference_trace.size(); ++index) {
    assert(reference_trace[index].stage == certified_trace[index].stage);
    assert(reference_trace[index].stage == static_trace[index].stage);
    assert(reference_trace[index].stage == incremental_trace[index].stage);
    assert(reference_trace[index].timestamp_ns == certified_trace[index].timestamp_ns);
    if (reference_trace[index].stage == TraceStage::Started ||
        reference_trace[index].stage == TraceStage::CompletedOnTime) {
      assert(certified_trace[index].thread_cpu_timestamp_ns.has_value());
      assert(!no_cpu_trace[index].thread_cpu_timestamp_ns.has_value());
    }
  }

  const auto overrun_trace = [](MtsEqLevel level) {
    std::atomic<std::uint64_t> now{5};
    RuntimeOptions options;
    options.queue_capacity = 2;
    options.policy = SchedulingPolicy::Pcas;
    options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 0, 100}, 3, 1000};
    options.release_forecasts = {{1, 80, 10, 0, {"job", 0, "run"}, 1, 1000},
                                 {1, 80, 10, 1, {"job", 1, "run"}, 1, 1000}};
    options.periodic_forecast_descriptors = {{"job", "run", 1, 100, 79, 2, 2, 10}};
    options.mts_eq_level = level;
    options.mts_eq_auto_recovery = true;
    options.tracing_enabled = true;
    options.monotonic_clock = [&now] { return now.load(); };
    options.thread_cpu_clock = [] { return std::optional<std::uint64_t>{13}; };
    VehicleServiceFramework runtime(options);
    assert(runtime.register_service("svc", [&now](const RuntimeRequest&) { now = 20; }));
    assert(runtime.start());
    RuntimeRequest first{{{"job", 0, "run"}, 1, 80, std::nullopt}, 1, 0, 10, 0};
    RuntimeRequest second{{{"job", 1, "run"}, 1, 80, std::nullopt}, 1, 0, 10, 1};
    const auto admitted = runtime.dispatch_same_release_batch({{"svc", first}, {"svc", second}});
    assert(admitted.size() == 2 && admitted[0] == DispatchResult::Accepted &&
           admitted[1] == DispatchResult::Accepted);
    assert(runtime.wait_idle(std::chrono::milliseconds{500}));
    runtime.stop();
    return std::make_pair(runtime.trace_snapshot(), runtime.counts());
  };
  const auto reference_overrun = overrun_trace(MtsEqLevel::Reference);
  const auto recovered_overrun = overrun_trace(MtsEqLevel::CertifiedBoundary);
  assert(recovered_overrun.second.acceleration_exception_overrun == 1);
  assert(recovered_overrun.second.mts_eq_recoveries == 1);
  assert(reference_overrun.first.size() == recovered_overrun.first.size());
  for (std::size_t index = 0; index < reference_overrun.first.size(); ++index) {
    const auto& left = reference_overrun.first[index];
    const auto& right = recovered_overrun.first[index];
    assert(left.id.sequence == right.id.sequence && left.stage == right.stage &&
           left.timestamp_ns == right.timestamp_ns && left.queue_depth == right.queue_depth);
  }
}
