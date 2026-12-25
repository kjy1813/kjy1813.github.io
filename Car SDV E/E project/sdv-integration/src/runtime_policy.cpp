#include "sdv/runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <unordered_set>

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

std::size_t edf_index(const std::vector<DispatchCandidate>& candidates) {
  std::size_t selected = 0;
  for (std::size_t index = 1; index < candidates.size(); ++index) {
    if (candidates[index].deadline_ns < candidates[selected].deadline_ns ||
        (candidates[index].deadline_ns == candidates[selected].deadline_ns &&
         candidates[index].enqueue_order < candidates[selected].enqueue_order)) {
      selected = index;
    }
  }
  return selected;
}

}

DispatchDecision select_release_aware(
    const SchedulingPolicy policy, const std::uint64_t now_ns,
    const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts,
    const ReleaseAwareOptions& options) {
  if (candidates.empty()) return {};
  const auto baseline = edf_index(candidates);
  std::size_t oldest = 0;
  auto earliest_defer_deadline = saturating_add(
      candidates.front().deferred_since_ns, options.max_defer_ns);
  for (std::size_t index = 1; index < candidates.size(); ++index) {
    const auto deadline = saturating_add(candidates[index].deferred_since_ns,
                                         options.max_defer_ns);
    if (deadline < earliest_defer_deadline ||
        (deadline == earliest_defer_deadline &&
         candidates[index].enqueue_order < candidates[oldest].enqueue_order)) {
      oldest = index;
      earliest_defer_deadline = deadline;
    }
  }
  if (now_ns >= earliest_defer_deadline) return {oldest, std::nullopt};
  const ReleaseForecast* threat = nullptr;
  std::uint64_t threat_latest_start = 0;
  std::size_t forecasts_examined = 0;
  std::unordered_set<std::uint64_t> queued_forecasts;
  queued_forecasts.reserve(candidates.size());
  for (const auto& candidate : candidates) {
    queued_forecasts.insert(candidate.forecast_index);
  }
  const auto horizon_end = saturating_add(now_ns, options.lookahead_ns);
  const auto minimum_release = now_ns >= options.release_jitter_ns
      ? saturating_add(now_ns - options.release_jitter_ns, 1)
      : 0;
  const auto first = std::lower_bound(
      forecasts.begin(), forecasts.end(), minimum_release,
      [](const auto& forecast, const auto release_ns) {
        return forecast.release_ns < release_ns;
      });
  const auto last = std::upper_bound(
      first, forecasts.end(), horizon_end,
      [](const auto release_ns, const auto& forecast) {
        return release_ns < forecast.release_ns;
      });
  if (policy == SchedulingPolicy::FixedLookaheadGuard) {
    const ReleaseForecast* guarded = nullptr;
    for (auto current = first; current != last; ++current) {
      const auto& forecast = *current;
      ++forecasts_examined;
      const auto jitter_end = saturating_add(forecast.release_ns,
                                             options.release_jitter_ns);
      const auto guard_start = forecast.release_ns > options.guard_ns
                                   ? forecast.release_ns - options.guard_ns
                                   : 0;
      if (now_ns < guard_start || now_ns >= jitter_end ||
          queued_forecasts.find(forecast.forecast_index) !=
              queued_forecasts.end()) {
        continue;
      }
      if (guarded == nullptr || forecast.release_ns < guarded->release_ns ||
          (forecast.release_ns == guarded->release_ns &&
           forecast.forecast_index < guarded->forecast_index)) {
        guarded = &forecast;
      }
    }
    if (guarded == nullptr) {
      return {baseline, std::nullopt, forecasts_examined};
    }
    return {std::nullopt,
            std::min(earliest_defer_deadline,
                     saturating_add(guarded->release_ns,
                                    options.release_jitter_ns)),
            forecasts_examined};
  }
  for (auto current = first; current != last; ++current) {
    const auto& forecast = *current;
    ++forecasts_examined;
    const auto jitter_end = saturating_add(forecast.release_ns,
                                           options.release_jitter_ns);
    const auto latest_start = guarded_latest_start(forecast, options.guard_ns);
    if (now_ns >= jitter_end || now_ns >= latest_start ||
        queued_forecasts.find(forecast.forecast_index) != queued_forecasts.end()) {
      continue;
    }
    const auto baseline_finish = saturating_add(
        now_ns, saturating_add(candidates[baseline].estimated_cost_ns,
                               options.guard_ns));
    if (baseline_finish <= latest_start) continue;
    if (threat == nullptr || latest_start < threat_latest_start ||
        (latest_start == threat_latest_start &&
         forecast.release_ns < threat->release_ns) ||
        (latest_start == threat_latest_start &&
         forecast.release_ns == threat->release_ns &&
         forecast.forecast_index < threat->forecast_index)) {
      threat = &forecast;
      threat_latest_start = latest_start;
    }
  }
  if (threat == nullptr) return {baseline, std::nullopt, forecasts_examined};

  if (policy == SchedulingPolicy::ReleaseAwareCostSlack &&
      now_ns < threat->release_ns) {
    const auto guarded_future_cost = saturating_add(
        threat->estimated_cost_ns, options.guard_ns);
    const auto latest_future_start =
        threat->deadline_ns > guarded_future_cost
            ? threat->deadline_ns - guarded_future_cost
            : 0;
    std::optional<std::size_t> gap_candidate;
    for (std::size_t index = 0; index < candidates.size(); ++index) {
      const auto finish = saturating_add(
          now_ns, saturating_add(candidates[index].estimated_cost_ns,
                                 options.guard_ns));
      if (finish > latest_future_start ||
          finish > candidates[index].deadline_ns) {
        continue;
      }
      if (!gap_candidate.has_value() ||
          candidates[index].deadline_ns < candidates[*gap_candidate].deadline_ns ||
          (candidates[index].deadline_ns ==
               candidates[*gap_candidate].deadline_ns &&
           candidates[index].enqueue_order <
               candidates[*gap_candidate].enqueue_order)) {
        gap_candidate = index;
      }
    }
    if (gap_candidate.has_value()) {
      return {*gap_candidate, std::nullopt, forecasts_examined};
    }
  }

  const auto jitter_deadline = saturating_add(threat->release_ns,
                                               options.release_jitter_ns);
  return {std::nullopt,
          std::min({earliest_defer_deadline, jitter_deadline,
                    threat_latest_start}),
          forecasts_examined};
}

bool VehicleServiceFramework::precedes(const QueuedRequest& left,
                                       const QueuedRequest& right) const {
  switch (options_.policy) {
    case SchedulingPolicy::Fifo:
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::StaticPriority:
      if (left.request.priority != right.request.priority) {
        return left.request.priority > right.request.priority;
      }
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::EarliestDeadlineFirst:
    case SchedulingPolicy::FixedLookaheadGuard:
    case SchedulingPolicy::ReleaseAwareEdf:
    case SchedulingPolicy::ReleaseAwareCostSlack:
      if (left.request.release.deadline_ns != right.request.release.deadline_ns) {
        return left.request.release.deadline_ns < right.request.release.deadline_ns;
      }
      return left.enqueue_order < right.enqueue_order;
  }
  return left.enqueue_order < right.enqueue_order;
}

DispatchDecision VehicleServiceFramework::next_dispatch(
    const std::uint64_t now_ns) {
  std::optional<std::size_t> earliest_expired;
  std::optional<std::uint64_t> earliest_ttl;
  for (std::size_t index = 0; index < queue_.size(); ++index) {
    const auto ttl = queue_[index].request.release.ttl_expiry_ns;
    if (!ttl.has_value()) continue;
    if (*ttl <= now_ns &&
        (!earliest_expired.has_value() ||
         queue_[index].enqueue_order < queue_[*earliest_expired].enqueue_order)) {
      earliest_expired = index;
    }
    if (!earliest_ttl.has_value() || *ttl < *earliest_ttl) earliest_ttl = *ttl;
  }
  if (earliest_expired.has_value()) return {*earliest_expired, std::nullopt};

  if (!options_.release_aware.has_value() || stopping_) {
    auto selected = queue_.cbegin();
    for (auto current = std::next(queue_.cbegin()); current != queue_.cend();
         ++current) {
      if (precedes(*current, *selected)) selected = current;
    }
    return {static_cast<std::size_t>(std::distance(queue_.cbegin(), selected)),
            std::nullopt};
  }
  std::vector<DispatchCandidate> candidates;
  candidates.reserve(queue_.size());
  for (const auto& queued : queue_) {
    candidates.push_back(DispatchCandidate{
        queued.request.release.release_ns, queued.request.release.deadline_ns,
        queued.request.estimated_cost_ns, queued.enqueue_order,
        queued.request.actual_release_ns, queued.request.forecast_index});
  }
  std::vector<ReleaseForecast> unseen_forecasts;
  if (const auto threat = most_constrained_forecast(now_ns)) {
    unseen_forecasts.push_back(*threat);
  }
  auto decision = select_release_aware(options_.policy, now_ns, candidates,
                                       unseen_forecasts,
                                       *options_.release_aware);
  if (!decision.selected_index.has_value() && earliest_ttl.has_value() &&
      (!decision.wake_ns.has_value() || *earliest_ttl < *decision.wake_ns)) {
    decision.wake_ns = earliest_ttl;
  }
  return decision;
}

}
