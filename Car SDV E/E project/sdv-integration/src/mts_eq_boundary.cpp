#include "sdv/runtime.hpp"

#include <limits>

namespace zonalsdv::sdv::mts_eq {
namespace {

std::uint64_t saturated_add(const std::uint64_t left, const std::uint64_t right) {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  return left > maximum - right ? maximum : left + right;
}

}

std::optional<DispatchDecision> select_boundary(
    const std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts, const PcasOptions& options) {
  if (candidates.empty() ||
      options.intervention == PolicyIntervention::PcasNoCounterfactual) {
    return std::nullopt;
  }
  for (const auto& candidate : candidates) {
    if (candidate.estimated_cost_ns == 0) return std::nullopt;
  }
  std::optional<std::size_t> selected;
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    const auto since = candidates[index].deferred_since_ns;
    const auto interval = options.release_aware.max_defer_ns;
    const auto cap = since > maximum - interval ? maximum : since + interval;
    if (cap <= now_ns &&
        (!selected || since < candidates[*selected].deferred_since_ns)) {
      selected = index;
    }
  }
  if (selected) {
    DispatchDecision result{selected, std::nullopt, 0, PcasAction::ForcedDefer,
                            PcasFallbackReason::ConstraintUncertain};
    result.pcas_prediction_step_budget = options.prediction_step_budget;
    result.pcas_work.recorded = options.work_diagnostics;
    return result;
  }
  if (options.intervention == PolicyIntervention::PcasNoRiskGate) return std::nullopt;
  std::size_t baseline = 0;
  for (std::size_t index = 1; index < candidates.size(); ++index) {
    if (candidates[index].deadline_ns < candidates[baseline].deadline_ns ||
        (candidates[index].deadline_ns == candidates[baseline].deadline_ns &&
         candidates[index].enqueue_order < candidates[baseline].enqueue_order)) {
      baseline = index;
    }
  }
  const auto finish = saturated_add(now_ns, saturated_add(
      candidates[baseline].estimated_cost_ns, options.release_aware.guard_ns));
  if (finish > candidates[baseline].deadline_ns) return std::nullopt;
  if (forecasts.size() > 1) return std::nullopt;
  if (!forecasts.empty()) {
    const auto& forecast = forecasts.front();
    if (options.counterfactual_budget == 0 ||
        candidates.size() - 1 > options.counterfactual_budget ||
        options.prediction_step_budget == 0 ||
        forecast.release_ns <= now_ns ||
        forecast.release_ns > saturated_add(now_ns, options.release_aware.lookahead_ns) ||
        !forecast.observed_at_ns || !forecast.confidence_milli ||
        *forecast.confidence_milli > 1000 ||
        *forecast.confidence_milli < options.minimum_confidence_milli ||
        *forecast.observed_at_ns > now_ns || options.forecast_stale_after_ns == 0 ||
        now_ns > saturated_add(*forecast.observed_at_ns, options.forecast_stale_after_ns) ||
        forecast.estimated_cost_ns == 0 || forecast.deadline_ns < forecast.release_ns) {
      return std::nullopt;
    }
    const auto guarded_cost = saturated_add(forecast.estimated_cost_ns,
                                            options.release_aware.guard_ns);
    const auto latest_start = forecast.deadline_ns > guarded_cost
        ? forecast.deadline_ns - guarded_cost : 0;
    if (finish > latest_start) return std::nullopt;
  }
  DispatchDecision result{baseline, std::nullopt, 0, PcasAction::EdfFastPath,
                          PcasFallbackReason::None, forecasts.size()};
  result.pcas_prediction_steps = forecasts.size();
  result.pcas_prediction_step_budget = options.prediction_step_budget;
  result.pcas_work.recorded = options.work_diagnostics;
  if (options.work_diagnostics && !forecasts.empty()) {
    result.pcas_work.forecast_visits = 1;
    result.pcas_work.forecast_charged = 1;
  }
  return result;
}

}
