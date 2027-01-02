#include "sdv/runtime.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static void queue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    runtime.queue_.push_back({std::move(request), {}, runtime.queue_.size()});
  }
  static DispatchDecision decide(VehicleServiceFramework& runtime, std::uint64_t now) {
    return runtime.next_dispatch(now);
  }
  static void mismatch(VehicleServiceFramework& runtime) {
    runtime.invalidate_pcas_acceleration_locked(VehicleServiceFramework::AccelerationException::Mismatch);
  }
};
}

bool same(const DispatchDecision& left, const DispatchDecision& right) {
  const auto& lw = left.pcas_work;
  const auto& rw = right.pcas_work;
  return left.selected_index == right.selected_index && left.wake_ns == right.wake_ns &&
      left.forecasts_examined == right.forecasts_examined && left.pcas_action == right.pcas_action &&
      left.pcas_fallback_reason == right.pcas_fallback_reason &&
      left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
      left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
      left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
      left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
      left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
      left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
      left.pcas_prediction_steps == right.pcas_prediction_steps &&
      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget &&
      lw.recorded == rw.recorded && lw.forecast_visits == rw.forecast_visits &&
      lw.forecast_charged == rw.forecast_charged && lw.alternative_attempts == rw.alternative_attempts &&
      lw.baseline_entries == rw.baseline_entries && lw.baseline_completions == rw.baseline_completions &&
      lw.alternative_entries == rw.alternative_entries && lw.alternative_completions == rw.alternative_completions &&
      lw.wait_entries == rw.wait_entries && lw.wait_completions == rw.wait_completions;
}

int main() {
  PcasOptions options{ReleaseAwareOptions{100, 5, 2, 100}, 3, 100, 1000};
  options.work_diagnostics = true;
  for (std::uint64_t first = 1; first <= 6; ++first) {
    for (std::uint64_t second = 1; second <= 6; ++second) {
      for (std::uint64_t future_cost = 1; future_cost <= 6; ++future_cost) {
        for (std::uint64_t jitter = 0; jitter <= 4; ++jitter) {
          options.release_aware.release_jitter_ns = jitter;
          const std::vector<DispatchCandidate> candidates{
              {1, 40, first, 0, 1, 0}, {1, 50, second, 1, 1, 1}};
          const std::vector<ReleaseForecast> forecasts{
              {20, 30, future_cost, 2, {"future", 0, "run"}, 1, 1000}};
          const auto expected = select_pcas(10, candidates, forecasts, options);
          const auto result = mts_eq::select_boundary(10, candidates, forecasts, options);
          if (expected.pcas_action == PcasAction::EdfFastPath) {
            assert(result && same(*result, expected));
          }
          if (result) assert(same(*result, expected));
        }
      }
    }
  }
  const std::vector<DispatchCandidate> candidates{{1, 20, 8, 0, 1, 0}};
  const std::vector<ReleaseForecast> forecasts{{15, 30, 8, 1, {"f", 0, "run"}, 1, 1000}};
  const auto equality = mts_eq::select_boundary(10, candidates, forecasts, options);
  assert(equality && same(*equality, select_pcas(10, candidates, forecasts, options)));
  const auto before = mts_eq::select_boundary(9, candidates, forecasts, options);
  assert(before && same(*before, select_pcas(9, candidates, forecasts, options)));
  assert(!mts_eq::select_boundary(11, candidates, forecasts, options));
  auto age_options = options;
  age_options.forecast_stale_after_ns = 9;
  auto age_candidate = candidates;
  age_candidate[0].deadline_ns = 100;
  age_candidate[0].estimated_cost_ns = 6;
  const auto age_equal = mts_eq::select_boundary(10, age_candidate, forecasts, age_options);
  assert(age_equal && same(*age_equal, select_pcas(10, age_candidate, forecasts, age_options)));
  assert(!mts_eq::select_boundary(11, age_candidate, forecasts, age_options));
  auto stale = forecasts;
  stale[0].observed_at_ns.reset();
  assert(!mts_eq::select_boundary(10, candidates, stale, options));
  auto unsafe = candidates;
  unsafe[0].estimated_cost_ns = 9;
  assert(!mts_eq::select_boundary(10, unsafe, forecasts, options));
  auto gate_disabled = options;
  gate_disabled.intervention = PolicyIntervention::PcasNoRiskGate;
  assert(!mts_eq::select_boundary(10, candidates, forecasts, gate_disabled));
  auto capped = options;
  capped.counterfactual_budget = 0;
  assert(!mts_eq::select_boundary(10, candidates, forecasts, capped));
  auto two_forecasts = forecasts;
  two_forecasts.push_back(forecasts.front());
  assert(!mts_eq::select_boundary(10, candidates, two_forecasts, options));
  options.prediction_step_budget = 0;
  assert(!mts_eq::select_boundary(10, candidates, forecasts, options));
  options.counterfactual_budget = 0;
  const auto missing = mts_eq::select_boundary(10, candidates, {}, options);
  assert(missing && same(*missing, select_pcas(10, candidates, {}, options)));

  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  const std::vector<DispatchCandidate> saturated{{0, maximum, maximum, 0, maximum - 1, 0}};
  const auto saturated_result = mts_eq::select_boundary(maximum - 1, saturated, {}, options);
  assert(saturated_result && same(*saturated_result, select_pcas(maximum - 1, saturated, {}, options)));

  options.prediction_step_budget = 10000;
  options.counterfactual_budget = 3;
  RuntimeOptions runtime_options;
  runtime_options.policy = SchedulingPolicy::Pcas;
  runtime_options.pcas = options;
  runtime_options.release_forecasts = forecasts;
  runtime_options.periodic_forecast_descriptors = {{"f", "run", 15, 100, 15, 1, 1, 8}};
  runtime_options.mts_eq_level = MtsEqLevel::Reference;
  VehicleServiceFramework reference(runtime_options);
  runtime_options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  VehicleServiceFramework accelerated(runtime_options);
  RuntimeRequest item{{{"job", 0, "run"}, 1, 20, 15}, 1, 0, 8, 0};
  ForecastIndexTestAccess::queue(reference, item);
  ForecastIndexTestAccess::queue(accelerated, item);
  const auto original = ForecastIndexTestAccess::decide(reference, 10);
  const auto observed = ForecastIndexTestAccess::decide(accelerated, 10);
  assert(original.pcas_action == PcasAction::EdfFastPath && same(original, observed));
  assert(accelerated.counts().mts_eq_boundary_hits == 1);
  assert(accelerated.counts().mts_eq_fast_boundary_hits == 1);
  assert(same(ForecastIndexTestAccess::decide(reference, 15),
              ForecastIndexTestAccess::decide(accelerated, 15)));
  assert(accelerated.counts().mts_eq_boundary_hits == 1);
  assert(accelerated.counts().mts_eq_fast_boundary_hits == 1);
  ForecastIndexTestAccess::mismatch(accelerated);
  assert(same(ForecastIndexTestAccess::decide(reference, 10),
              ForecastIndexTestAccess::decide(accelerated, 10)));
  assert(accelerated.counts().mts_eq_boundary_hits == 1);
}
