#include "sdv/runtime.hpp"

#include <limits>

namespace zonalsdv::sdv {

void VehicleServiceFramework::mts_eq_recover_locked(const std::uint64_t now_ns) {
  if (!options_.mts_eq_auto_recovery || !acceleration_exception_latched_ ||
      mts_eq_recovery_blocked_ || !options_.pcas) {
    return;
  }
  if (!forecast_metadata_trustworthy_ || now_ns < forecast_metadata_valid_from_ ||
      now_ns > forecast_metadata_valid_through_ ||
      forecast_actual_observed_.size() != options_.release_forecasts.size()) {
    invalidate_pcas_acceleration_locked(AccelerationException::Metadata);
    return;
  }
  for (std::size_t position = 0; position < options_.release_forecasts.size(); ++position) {
    const auto release = options_.release_forecasts[position].release_ns;
    if (now_ns >= release && now_ns - release > options_.pcas->release_aware.release_jitter_ns &&
        !forecast_actual_observed_[position]) {
      invalidate_pcas_acceleration_locked(AccelerationException::Unobserved);
      return;
    }
  }
  const auto missing = std::numeric_limits<std::size_t>::max();
  if (!release_forecast_index_ready_ || release_forecast_tree_leaves_ == 0 ||
      release_forecast_tree_leaves_ < options_.release_forecasts.size() ||
      release_forecast_tree_.size() / 2 != release_forecast_tree_leaves_ ||
      release_forecast_tree_.size() % 2 != 0) return;
  for (std::size_t position = 0; position < options_.release_forecasts.size(); ++position) {
    const auto leaf = release_forecast_tree_[release_forecast_tree_leaves_ + position];
    if (leaf != missing && leaf != position) return;
  }
  initialize_static_forecast_metadata();
  if ((options_.pcas_static_periodic_metadata && static_forecast_latest_start_.empty()) ||
      (options_.pcas_incremental_periodic_index && incremental_position_tasks_.empty())) return;
  for (std::size_t position = 0; position < incremental_position_tasks_.size(); ++position) {
    if (release_forecast_tree_[release_forecast_tree_leaves_ + position] == missing) {
      incremental_task_positions_[incremental_position_tasks_[position]].erase(position);
    }
  }
  invalidate_mts_temporal_locked();
  acceleration_exception_latched_ = false;
  ++counts_.mts_eq_recoveries;
}

}
