#include "sdv/runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <new>
#include <utility>

namespace zonalsdv::sdv {
namespace {

std::uint64_t saturating_add(const std::uint64_t left,
                             const std::uint64_t right) {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  return left > maximum - right ? maximum : left + right;
}

std::uint64_t guarded_latest_start(const ReleaseForecast& forecast,
                                   const std::uint64_t guard_ns) {
  const auto guarded_cost = saturating_add(forecast.estimated_cost_ns, guard_ns);
  return forecast.deadline_ns > guarded_cost
             ? forecast.deadline_ns - guarded_cost
             : 0;
}

}

void VehicleServiceFramework::initialize_forecast_metadata_trust() {
  acceleration_exception_latched_ = false;
  mts_eq_recovery_blocked_ = false;
  forecast_metadata_trustworthy_ = true;
  forecast_metadata_valid_from_ = 0;
  forecast_metadata_valid_through_ = std::numeric_limits<std::uint64_t>::max();
  forecast_actual_observed_.clear();
  forecast_overdue_cursor_ = 0;
  if (options_.policy != SchedulingPolicy::Pcas || !options_.pcas ||
      (!options_.pcas_forecast_query_cache && !options_.pcas_static_periodic_metadata &&
       !options_.pcas_incremental_periodic_index)) return;
  try {
    if (optional_setup_failure_step_ == 4) throw std::bad_alloc{};
    forecast_actual_observed_.assign(options_.release_forecasts.size(), false);
  } catch (const std::bad_alloc&) {
    forecast_metadata_trustworthy_ = false;
    ++counts_.optional_metadata_allocation_failures;
    return;
  }
  for (const auto& forecast : options_.release_forecasts) {
    if (!forecast.observed_at_ns || !forecast.confidence_milli ||
        *forecast.confidence_milli > 1000 ||
        *forecast.confidence_milli < options_.pcas->minimum_confidence_milli ||
        options_.pcas->forecast_stale_after_ns == 0 ||
        forecast.estimated_cost_ns == 0 || forecast.deadline_ns < forecast.release_ns) {
      forecast_metadata_trustworthy_ = false;
      continue;
    }
    forecast_metadata_valid_from_ = std::max(forecast_metadata_valid_from_, *forecast.observed_at_ns);
    forecast_metadata_valid_through_ = std::min(
        forecast_metadata_valid_through_,
        saturating_add(*forecast.observed_at_ns, options_.pcas->forecast_stale_after_ns));
  }
}

void VehicleServiceFramework::invalidate_pcas_acceleration_locked(
    const AccelerationException reason) {
  invalidate_mts_temporal_locked();
  if (options_.policy != SchedulingPolicy::Pcas ||
      (!options_.pcas_forecast_query_cache && !options_.pcas_static_periodic_metadata &&
       !options_.pcas_incremental_periodic_index)) return;
  if (reason != AccelerationException::Overrun &&
      reason != AccelerationException::Jitter) {
    mts_eq_recovery_blocked_ = true;
  }
  switch (reason) {
    case AccelerationException::Jitter: ++counts_.acceleration_exception_jitter; break;
    case AccelerationException::Overrun: ++counts_.acceleration_exception_overrun; break;
    case AccelerationException::Metadata: ++counts_.acceleration_exception_metadata; break;
    case AccelerationException::Mismatch: ++counts_.acceleration_exception_mismatch; break;
    case AccelerationException::Unobserved: ++counts_.acceleration_exception_unobserved; break;
  }
  if (!options_.mts_eq_auto_recovery ||
      (reason != AccelerationException::Overrun && reason != AccelerationException::Jitter)) {
    static_forecast_latest_start_.clear();
  }
  if (acceleration_exception_latched_) return;
  acceleration_exception_latched_ = true;
  ++counts_.acceleration_exception_transitions;
  if (forecast_query_cache_) ++counts_.forecast_cache_invalidations;
  forecast_query_cache_.reset();
  incremental_task_positions_.clear();
  incremental_position_tasks_.clear();
  incremental_last_query_ns_.reset();
}

void VehicleServiceFramework::initialize_static_forecast_metadata() {
  static_forecast_latest_start_.clear();
  incremental_task_positions_.clear();
  incremental_position_tasks_.clear();
  incremental_last_query_ns_.reset();
  if ((!options_.pcas_static_periodic_metadata &&
       !options_.pcas_incremental_periodic_index) ||
      options_.policy != SchedulingPolicy::Pcas || !options_.pcas ||
      options_.release_forecasts.empty()) return;
  try {
  if (optional_setup_failure_step_ == 1) throw std::bad_alloc{};
  const auto& descriptors = options_.periodic_forecast_descriptors;
  std::unordered_map<std::string, std::size_t> tasks;
  std::vector<std::vector<bool>> seen;
  std::size_t total = 0;
  for (std::size_t index = 0; index < descriptors.size(); ++index) {
    const auto& descriptor = descriptors[index];
    if (descriptor.task_id.empty() || descriptor.run_id.empty() ||
        descriptor.period_ns == 0 || descriptor.relative_deadline_ns == 0 ||
        descriptor.burst_size == 0 || descriptor.count == 0 ||
        descriptor.burst_size > descriptor.count ||
        descriptor.count > options_.release_forecasts.size() - total ||
        !tasks.emplace(descriptor.task_id, index).second) return;
    total += static_cast<std::size_t>(descriptor.count);
    seen.emplace_back(static_cast<std::size_t>(descriptor.count), false);
  }
  if (total != options_.release_forecasts.size()) return;
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  std::vector<std::uint64_t> latest;
  std::vector<std::set<std::size_t>> task_positions;
  std::vector<std::size_t> position_tasks;
  std::unordered_set<std::uint64_t> forecast_indices;
  if (options_.pcas_static_periodic_metadata) {
    if (optional_setup_failure_step_ == 2) throw std::bad_alloc{};
    latest.reserve(total);
  }
  if (options_.pcas_incremental_periodic_index) {
    task_positions.resize(descriptors.size());
    position_tasks.reserve(total);
  }
  std::size_t position = 0;
  for (const auto& forecast : options_.release_forecasts) {
    if (!forecast_indices.insert(forecast.forecast_index).second) return;
    const auto found = tasks.find(forecast.id.task_id);
    if (found == tasks.end()) return;
    const auto task_index = found->second;
    const auto& descriptor = descriptors[task_index];
    const auto sequence = forecast.id.sequence;
    if (forecast.id.run_id != descriptor.run_id || sequence >= descriptor.count ||
        seen[task_index][sequence]) return;
    const auto group = sequence / descriptor.burst_size;
    if (group > (maximum - descriptor.first_release_ns) / descriptor.period_ns) return;
    const auto release = descriptor.first_release_ns + group * descriptor.period_ns;
    if (release > maximum - descriptor.relative_deadline_ns ||
        forecast.release_ns != release ||
        forecast.deadline_ns != release + descriptor.relative_deadline_ns ||
        forecast.estimated_cost_ns != descriptor.estimated_cost_ns) return;
    seen[task_index][sequence] = true;
    if (options_.pcas_static_periodic_metadata) {
      latest.push_back(guarded_latest_start(forecast, options_.pcas->release_aware.guard_ns));
      ++counts_.static_metadata_values_prepared;
    }
    if (options_.pcas_incremental_periodic_index) {
      if (optional_setup_failure_step_ == 3 && position == 1) throw std::bad_alloc{};
      task_positions[task_index].insert(position);
      position_tasks.push_back(task_index);
      ++counts_.incremental_index_nodes_prepared;
    }
    ++position;
  }
  if (options_.pcas_static_periodic_metadata) {
    static_forecast_latest_start_ = std::move(latest);
    ++counts_.static_metadata_builds;
  }
  if (options_.pcas_incremental_periodic_index) {
    incremental_task_positions_ = std::move(task_positions);
    incremental_position_tasks_ = std::move(position_tasks);
    ++counts_.incremental_index_builds;
  }
  } catch (const std::bad_alloc&) {
    static_forecast_latest_start_.clear();
    incremental_task_positions_.clear();
    incremental_position_tasks_.clear();
    ++counts_.optional_metadata_allocation_failures;
  }
}

std::uint64_t VehicleServiceFramework::forecast_latest_start(
    const std::size_t position) const {
  if (!static_forecast_latest_start_.empty()) return static_forecast_latest_start_[position];
  const auto guard = options_.policy == SchedulingPolicy::Pcas
      ? options_.pcas->release_aware.guard_ns : options_.release_aware->guard_ns;
  return guarded_latest_start(options_.release_forecasts[position], guard);
}

std::size_t VehicleServiceFramework::choose_forecast_position(
    const std::size_t left, const std::size_t right) const {
  const auto missing = std::numeric_limits<std::size_t>::max();
  if (left == missing) return right;
  if (right == missing) return left;
  const auto& left_forecast = options_.release_forecasts[left];
  const auto& right_forecast = options_.release_forecasts[right];
  if (options_.policy == SchedulingPolicy::FixedLookaheadGuard) {
    if (left_forecast.release_ns != right_forecast.release_ns) {
      return left_forecast.release_ns < right_forecast.release_ns ? left : right;
    }
    return left_forecast.forecast_index < right_forecast.forecast_index
               ? left
               : right;
  }
  const auto left_latest = forecast_latest_start(left);
  const auto right_latest = forecast_latest_start(right);
  if (left_latest != right_latest) {
    return left_latest < right_latest ? left : right;
  }
  if (left_forecast.release_ns != right_forecast.release_ns) {
    return left_forecast.release_ns < right_forecast.release_ns ? left : right;
  }
  return left_forecast.forecast_index < right_forecast.forecast_index
             ? left
             : right;
}

void VehicleServiceFramework::remove_forecast_position(
    const std::size_t position) {
  const auto missing = std::numeric_limits<std::size_t>::max();
  auto node = release_forecast_tree_leaves_ + position;
  if (node >= release_forecast_tree_.size() ||
      release_forecast_tree_[node] == missing) {
    return;
  }
  invalidate_mts_temporal_locked();
  if (forecast_query_cache_) ++counts_.forecast_cache_invalidations;
  forecast_query_cache_.reset();
  if (!incremental_position_tasks_.empty()) {
    incremental_task_positions_[incremental_position_tasks_[position]].erase(position);
    ++counts_.incremental_index_removals;
  }
  release_forecast_tree_[node] = missing;
  while (node > 1) {
    node /= 2;
    release_forecast_tree_[node] = choose_forecast_position(
        release_forecast_tree_[node * 2],
        release_forecast_tree_[node * 2 + 1]);
  }
}

void VehicleServiceFramework::observe_forecast_locked(
    const std::uint64_t forecast_index) {
  const auto found = release_forecast_positions_.find(forecast_index);
  if (found != release_forecast_positions_.end()) {
    invalidate_mts_temporal_locked();
    if (!forecast_actual_observed_.empty()) forecast_actual_observed_[found->second] = true;
    remove_forecast_position(found->second);
  }
}

std::optional<ReleaseForecast>
VehicleServiceFramework::most_constrained_forecast(
    const std::uint64_t now_ns) {
  mts_eq_recover_locked(now_ns);
  if (options_.policy == SchedulingPolicy::Pcas &&
      (options_.pcas_forecast_query_cache || options_.pcas_static_periodic_metadata ||
       options_.pcas_incremental_periodic_index)) {
    if (!acceleration_exception_latched_ &&
        (!forecast_metadata_trustworthy_ || now_ns < forecast_metadata_valid_from_ ||
         now_ns > forecast_metadata_valid_through_)) {
      invalidate_pcas_acceleration_locked(AccelerationException::Metadata);
    }
    while (!acceleration_exception_latched_ &&
           forecast_overdue_cursor_ < options_.release_forecasts.size()) {
      const auto& forecast = options_.release_forecasts[forecast_overdue_cursor_];
      if (now_ns < forecast.release_ns ||
          now_ns - forecast.release_ns <= options_.pcas->release_aware.release_jitter_ns) break;
      if (!forecast_actual_observed_[forecast_overdue_cursor_]) {
        invalidate_pcas_acceleration_locked(AccelerationException::Unobserved);
        break;
      }
      ++forecast_overdue_cursor_;
    }
    if (acceleration_exception_latched_) ++counts_.acceleration_exception_reference_queries;
  }
  bool incremental_allowed = false;
  if (options_.policy == SchedulingPolicy::Pcas && options_.pcas_incremental_periodic_index) {
    const bool regressed = incremental_last_query_ns_ && now_ns < *incremental_last_query_ns_;
    incremental_last_query_ns_ = now_ns;
    if (regressed) {
      ++counts_.incremental_index_regressions;
    }
    incremental_allowed = !acceleration_exception_latched_ && !regressed &&
                          !incremental_task_positions_.empty();
    if (!incremental_allowed) {
      ++counts_.incremental_index_fallbacks;
      if (forecast_query_cache_) {
        if (now_ns < forecast_query_cache_->last_query_ns) {
          ++counts_.forecast_cache_clock_regressions;
        }
        ++counts_.forecast_cache_invalidations;
        forecast_query_cache_.reset();
      }
    }
  }
  if (options_.policy == SchedulingPolicy::Pcas &&
      options_.pcas_forecast_query_cache && !acceleration_exception_latched_) {
    if (forecast_query_cache_) {
      auto& cached = *forecast_query_cache_;
      if (now_ns >= cached.last_query_ns && now_ns <= cached.valid_through_ns) {
        ++counts_.forecast_cache_hits;
        cached.last_query_ns = now_ns;
        return options_.release_forecasts[cached.position];
      }
      if (now_ns < cached.last_query_ns) {
        ++counts_.forecast_cache_clock_regressions;
      }
      ++counts_.forecast_cache_invalidations;
      forecast_query_cache_.reset();
    }
    ++counts_.forecast_cache_misses;
  }
  if (options_.policy == SchedulingPolicy::Pcas && options_.pcas_static_periodic_metadata) {
    if (static_forecast_latest_start_.empty()) ++counts_.static_metadata_fallbacks;
  }
  if (options_.policy == SchedulingPolicy::Pcas && !incremental_allowed) {
    ++counts_.forecast_cache_fallbacks;
  }
  if (options_.release_forecasts.empty()) return std::nullopt;
  const auto& release_options = options_.policy == SchedulingPolicy::Pcas
      ? options_.pcas->release_aware : *options_.release_aware;
  const auto horizon_end = saturating_add(now_ns, release_options.lookahead_ns);
  const auto minimum_release = now_ns >= release_options.release_jitter_ns
      ? saturating_add(now_ns - release_options.release_jitter_ns, 1)
      : 0;
  const auto first = std::lower_bound(
      options_.release_forecasts.begin(), options_.release_forecasts.end(),
      minimum_release, [](const auto& forecast, const auto release_ns) {
        return forecast.release_ns < release_ns;
      });
  const auto last = std::upper_bound(
      first, options_.release_forecasts.end(), horizon_end,
      [](const auto release_ns, const auto& forecast) {
        return release_ns < forecast.release_ns;
      });
  const auto first_position = static_cast<std::size_t>(
      std::distance(options_.release_forecasts.begin(), first));
  const auto last_position = static_cast<std::size_t>(
      std::distance(options_.release_forecasts.begin(), last));
  for (;;) {
    auto left = release_forecast_tree_leaves_ + first_position;
    auto right = release_forecast_tree_leaves_ + last_position;
    auto selected = std::numeric_limits<std::size_t>::max();
    if (incremental_allowed) {
      ++counts_.incremental_index_queries;
      for (const auto& positions : incremental_task_positions_) {
        const auto candidate = positions.lower_bound(first_position);
        if (candidate != positions.end() && *candidate < last_position) {
          selected = choose_forecast_position(selected, *candidate);
        }
      }
    }
    while (!incremental_allowed && left < right) {
      if ((left & 1U) != 0) {
        selected = choose_forecast_position(
            selected, release_forecast_tree_[left++]);
      }
      if ((right & 1U) != 0) {
        selected = choose_forecast_position(
            selected, release_forecast_tree_[--right]);
      }
      left /= 2;
      right /= 2;
    }
    if (selected == std::numeric_limits<std::size_t>::max()) {
      return std::nullopt;
    }
    const auto& forecast = options_.release_forecasts[selected];
    if (!static_forecast_latest_start_.empty()) ++counts_.static_metadata_queries;
    if (options_.policy == SchedulingPolicy::FixedLookaheadGuard ||
        now_ns < forecast_latest_start(selected)) {
      if (options_.policy == SchedulingPolicy::Pcas &&
          options_.pcas_forecast_query_cache && !acceleration_exception_latched_) {
        auto valid_through = forecast_latest_start(selected) - 1;
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        if (forecast.release_ns <= maximum - release_options.release_jitter_ns) {
          const auto jitter_end = forecast.release_ns + release_options.release_jitter_ns;
          if (jitter_end > 0) valid_through = std::min(valid_through, jitter_end - 1);
        }
        if (last != options_.release_forecasts.end()) {
          const auto entry = last->release_ns - release_options.lookahead_ns;
          valid_through = std::min(valid_through, entry - 1);
        }
        if (valid_through >= now_ns) {
          forecast_query_cache_ = ForecastQueryCache{selected, now_ns, valid_through};
        }
      }
      return forecast;
    }
    remove_forecast_position(selected);
  }
}

}
