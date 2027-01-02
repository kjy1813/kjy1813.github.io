#include "sdv/runtime.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace zonalsdv::sdv::mts_eq::replay {
namespace {

bool same_options(const PcasOptions& left, const PcasOptions& right) {
  return left.release_aware.lookahead_ns == right.release_aware.lookahead_ns &&
      left.release_aware.guard_ns == right.release_aware.guard_ns &&
      left.release_aware.max_defer_ns == right.release_aware.max_defer_ns &&
      left.counterfactual_budget == right.counterfactual_budget &&
      left.forecast_stale_after_ns == right.forecast_stale_after_ns &&
      left.minimum_confidence_milli == right.minimum_confidence_milli &&
      left.intervention == right.intervention &&
      left.prediction_step_budget == right.prediction_step_budget &&
      left.work_diagnostics == right.work_diagnostics;
}

bool same_structure(const DispatchCandidate& left, const DispatchCandidate& right) {
  return left.release_ns == right.release_ns && left.deadline_ns == right.deadline_ns &&
      left.enqueue_order == right.enqueue_order && left.deferred_since_ns == right.deferred_since_ns &&
      left.forecast_index == right.forecast_index;
}

}

std::optional<TemporalRegion> make_temporal_region(const TemporalState& state) {
  if (state.now_ns == 0 || state.version == 0 || state.candidates.empty() ||
      state.job_ids.size() != state.candidates.size() ||
      state.ttls.size() != state.candidates.size() ||
      state.commit_ns != state.now_ns ||
      !state.forecast_query_complete || !state.active_forecasts_empty ||
      !state.authority_valid_through_ns || !state.forecasts.empty() ||
      state.options.intervention != PolicyIntervention::None ||
      state.options.release_aware.release_jitter_ns > max_release_aware_interval_ns) return std::nullopt;
  std::size_t baseline = 0;
  for (std::size_t index = 0; index < state.candidates.size(); ++index) {
    const auto& candidate = state.candidates[index];
    if (candidate.estimated_cost_ns == 0 || state.job_ids[index].task_id.empty() ||
        state.job_ids[index].run_id.empty()) return std::nullopt;
    if (candidate.deadline_ns < state.candidates[baseline].deadline_ns ||
        (candidate.deadline_ns == state.candidates[baseline].deadline_ns &&
         candidate.enqueue_order < state.candidates[baseline].enqueue_order)) baseline = index;
  }
  const auto& selected = state.candidates[baseline];
  const auto guard = state.options.release_aware.guard_ns;
  if (selected.estimated_cost_ns > selected.deadline_ns ||
      guard > selected.deadline_ns - selected.estimated_cost_ns ||
      state.now_ns > selected.deadline_ns - selected.estimated_cost_ns - guard) return std::nullopt;
  const auto slack = selected.deadline_ns - selected.estimated_cost_ns - guard - state.now_ns;
  if (slack < 2) return std::nullopt;
  const auto cost_max = selected.estimated_cost_ns + slack / 2;
  auto through = std::min(selected.deadline_ns - guard - cost_max,
                          *state.authority_valid_through_ns);
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  for (std::size_t index = 0; index < state.candidates.size(); ++index) {
    const auto since = state.candidates[index].deferred_since_ns;
    const auto interval = state.options.release_aware.max_defer_ns;
    const auto cap = since > maximum - interval ? maximum : since + interval;
    if (cap <= state.now_ns || (state.ttls[index] && *state.ttls[index] <= state.now_ns)) return std::nullopt;
    through = std::min(through, cap - 1);
    if (state.ttls[index]) through = std::min(through, *state.ttls[index] - 1);
  }
  if (through <= state.now_ns) return std::nullopt;
  try {
    return TemporalRegion{state.now_ns, through, cost_max, baseline, state};
  } catch (const std::bad_alloc&) {
    return std::nullopt;
  }
}

std::optional<DispatchDecision> reuse_temporal_region(
    const TemporalRegion& region, const TemporalState& state) {
  const auto& original = region.snapshot;
  const auto checked = make_temporal_region(original);
  if (!checked || checked->valid_from_ns != region.valid_from_ns ||
      checked->valid_through_ns != region.valid_through_ns ||
      checked->selected_cost_max_ns != region.selected_cost_max_ns ||
      checked->selected_index != region.selected_index) return std::nullopt;
  if (state.version != original.version || state.now_ns < region.valid_from_ns ||
      state.now_ns > region.valid_through_ns || state.commit_ns < state.now_ns ||
      state.commit_ns > region.valid_through_ns || !state.forecast_query_complete ||
      !state.active_forecasts_empty || !state.authority_valid_through_ns ||
      state.authority_valid_through_ns != original.authority_valid_through_ns ||
      !state.forecasts.empty() ||
      state.ttls != original.ttls || state.candidates.size() != original.candidates.size() ||
      state.job_ids.size() != original.job_ids.size() ||
      !same_options(state.options, original.options) ||
      state.options.release_aware.release_jitter_ns > max_release_aware_interval_ns) return std::nullopt;
  for (std::size_t index = 0; index < state.candidates.size(); ++index) {
    if (!same_structure(state.candidates[index], original.candidates[index]) ||
        state.job_ids[index].run_id != original.job_ids[index].run_id ||
        state.job_ids[index].task_id != original.job_ids[index].task_id ||
        state.job_ids[index].sequence != original.job_ids[index].sequence ||
        state.candidates[index].estimated_cost_ns == 0) return std::nullopt;
  }
  if (state.candidates[region.selected_index].estimated_cost_ns > region.selected_cost_max_ns) return std::nullopt;
  DispatchDecision result{region.selected_index, std::nullopt, 0, PcasAction::EdfFastPath,
                          PcasFallbackReason::None};
  result.pcas_prediction_step_budget = state.options.prediction_step_budget;
  result.pcas_work.recorded = state.options.work_diagnostics;
  return result;
}

}
