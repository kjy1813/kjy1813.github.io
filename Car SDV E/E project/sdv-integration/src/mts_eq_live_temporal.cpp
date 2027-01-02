#include "sdv/runtime.hpp"
#include "sdv/mts_eq_decision_compare.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace zonalsdv::sdv {
bool same_mts_decision(const DispatchDecision& left, const DispatchDecision& right) {
  const auto& first = left.pcas_work;
  const auto& second = right.pcas_work;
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
      first.recorded == second.recorded && first.forecast_visits == second.forecast_visits &&
      first.forecast_charged == second.forecast_charged &&
      first.alternative_attempts == second.alternative_attempts &&
      first.baseline_entries == second.baseline_entries && first.baseline_completions == second.baseline_completions &&
      first.alternative_entries == second.alternative_entries && first.alternative_completions == second.alternative_completions &&
      first.wait_entries == second.wait_entries && first.wait_completions == second.wait_completions;
}

bool VehicleServiceFramework::mts_temporal_timestamps_trusted_locked() const {
  if (counts_.clock_failed || !forecast_timestamps_trusted_ ||
      !std::all_of(options_.release_forecasts.begin(), options_.release_forecasts.end(),
                   [this](const auto& forecast) {
                     return forecast.timestamp_capability &&
                         forecast.timestamp_capability->kind_ == TimestampCapability::Kind::Forecast &&
                         forecast_timestamp_trusted_locked(forecast);
                   })) {
    return false;
  }
  return std::all_of(queue_.begin(), queue_.end(), [this](const auto& entry) {
    const auto forecast = release_forecasts_by_index_.find(entry.request.forecast_index);
    return !entry.request.result_freshness && entry.timestamp_trusted &&
            entry.request.timestamp_capability &&
            entry.request.timestamp_capability->kind_ == TimestampCapability::Kind::Event &&
           forecast != release_forecasts_by_index_.end() &&
           request_timestamp_trusted_locked(entry.request, forecast->second);
  });
}

void VehicleServiceFramework::invalidate_mts_temporal_locked() {
  if (options_.mts_eq_level != MtsEqLevel::CertifiedBoundary) return;
  if (mts_temporal_region_) ++counts_.mts_eq_temporal_invalidations;
  mts_temporal_region_.reset();
  mts_temporal_pending_ = false;
  if (mts_temporal_version_ == std::numeric_limits<std::uint64_t>::max()) {
    mts_temporal_version_exhausted_ = true;
  } else {
    ++mts_temporal_version_;
  }
}

std::optional<DispatchDecision> VehicleServiceFramework::select_mts_temporal_locked(
    const std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts) {
  mts_temporal_pending_ = false;
  if (options_.mts_eq_level != MtsEqLevel::CertifiedBoundary || !options_.mts_eq_boundary ||
      !options_.pcas || mts_temporal_version_exhausted_) return std::nullopt;
  if (mts_temporal_last_query_ns_ && now_ns < *mts_temporal_last_query_ns_) {
    invalidate_mts_temporal_locked();
    mts_temporal_last_query_ns_ = now_ns;
    mts_temporal_require_reference_ = true;
    return std::nullopt;
  }
  mts_temporal_last_query_ns_ = now_ns;
  if (!mts_temporal_timestamps_trusted_locked() ||
      acceleration_exception_latched_ || !forecast_metadata_trustworthy_ ||
      now_ns < forecast_metadata_valid_from_ || now_ns > forecast_metadata_valid_through_ ||
      !forecasts.empty() || !release_forecast_index_ready_ ||
      release_forecast_tree_leaves_ == 0 ||
      release_forecast_tree_leaves_ < options_.release_forecasts.size() ||
      release_forecast_tree_.size() / 2 != release_forecast_tree_leaves_ ||
      release_forecast_tree_.size() % 2 != 0 ||
      forecast_actual_observed_.size() != options_.release_forecasts.size()) {
    if (mts_temporal_region_) {
      invalidate_mts_temporal_locked();
      mts_temporal_require_reference_ = true;
    }
    return std::nullopt;
  }
  const auto missing = std::numeric_limits<std::size_t>::max();
  for (std::size_t index = 0; index < options_.release_forecasts.size(); ++index) {
    if (!forecast_actual_observed_[index] ||
        release_forecast_tree_[release_forecast_tree_leaves_ + index] != missing) {
      if (mts_temporal_region_) {
        invalidate_mts_temporal_locked();
        mts_temporal_require_reference_ = true;
      }
      return std::nullopt;
    }
  }
  try {
    mts_eq::replay::TemporalState state{now_ns, now_ns, mts_temporal_version_, candidates,
        {}, {}, {}, true, true, forecast_metadata_valid_through_, *options_.pcas};
    state.job_ids.reserve(queue_.size());
    state.ttls.reserve(queue_.size());
    for (const auto& entry : queue_) {
      state.job_ids.push_back(entry.request.release.id);
      state.ttls.push_back(entry.request.release.ttl_expiry_ns);
    }
    const bool reused = mts_temporal_region_.has_value();
    if (!mts_temporal_region_) {
      mts_temporal_region_ = mts_eq::replay::make_temporal_region(state);
      if (mts_temporal_region_) ++counts_.mts_eq_temporal_builds;
    }
    if (!mts_temporal_region_) return std::nullopt;
    const auto decision = mts_eq::replay::reuse_temporal_region(*mts_temporal_region_, state);
    if (!decision) {
      invalidate_mts_temporal_locked();
      mts_temporal_require_reference_ = true;
      return std::nullopt;
    }
    const auto reference = select_pcas(now_ns, candidates, forecasts, *options_.pcas);
    if (!same_mts_decision(*decision, reference)) {
      invalidate_mts_temporal_locked();
      mts_temporal_require_reference_ = true;
      return std::nullopt;
    }
    mts_temporal_pending_ = true;
    mts_temporal_pending_through_ = mts_temporal_region_->valid_through_ns;
    mts_temporal_reference_ = reference;
    ++counts_.mts_eq_temporal_uses;
    if (reused) ++counts_.mts_eq_temporal_reuse_hits;
    return decision;
  } catch (const std::bad_alloc&) {
    invalidate_mts_temporal_locked();
    mts_temporal_require_reference_ = true;
    return std::nullopt;
  }
}

bool VehicleServiceFramework::validate_mts_temporal_commit_locked(const std::uint64_t now_ns) {
  if (!mts_temporal_pending_ || !mts_temporal_region_ ||
      !mts_temporal_timestamps_trusted_locked()) return false;
  try {
    auto state = mts_temporal_region_->snapshot;
    state.now_ns = now_ns;
    state.commit_ns = now_ns;
    state.version = mts_temporal_version_;
    const auto decision = mts_eq::replay::reuse_temporal_region(*mts_temporal_region_, state);
    return decision && same_mts_decision(*decision, mts_temporal_reference_);
  } catch (const std::bad_alloc&) {
    return false;
  }
}

}
