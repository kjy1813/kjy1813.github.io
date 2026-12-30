#include "sdv/runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>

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
  const auto guard_ns = options_.policy == SchedulingPolicy::Pcas
      ? options_.pcas->release_aware.guard_ns
      : options_.release_aware->guard_ns;
  const auto left_latest = guarded_latest_start(left_forecast, guard_ns);
  const auto right_latest = guarded_latest_start(right_forecast, guard_ns);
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
    remove_forecast_position(found->second);
  }
}

std::optional<ReleaseForecast>
VehicleServiceFramework::most_constrained_forecast(
    const std::uint64_t now_ns) {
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
    while (left < right) {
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
    if (options_.policy == SchedulingPolicy::FixedLookaheadGuard ||
        now_ns < guarded_latest_start(forecast, release_options.guard_ns)) {
      return forecast;
    }
    remove_forecast_position(selected);
  }
}

}
