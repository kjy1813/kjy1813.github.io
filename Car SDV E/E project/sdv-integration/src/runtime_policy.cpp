#include "sdv/runtime.hpp"
#include "sdv/mts_eq_decision_compare.hpp"

#ifdef SDV_PHASE_PROFILE
#include "sdv/diagnostic_phase_profile.hpp"
#else
#define SDV_PROFILE_SCOPE(name) ((void)0)
#endif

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
  // Mandatory EDF ordering is bounded by the runtime queue capacity, not the
  // PCAS prediction-step budget, and is not part of counterfactual simulation.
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

struct PredictedJob {
  std::uint64_t release_ns;
  std::uint64_t deadline_ns;
  std::uint64_t cost_ns;
  std::uint64_t enqueue_order;
  bool completed{false};
};

struct PredictionStepBudget {
  explicit PredictionStepBudget(const std::uint64_t limit) : limit(limit) {}

  bool charge() {
    if (used >= limit) {
      exhausted = true;
      return false;
    }
    ++used;
    return true;
  }

  bool charge_scan(const std::size_t count) {
    if (count > limit - used) {
      used = limit;
      exhausted = true;
      return false;
    }
    used += count;
    return true;
  }

  std::uint64_t limit;
  std::uint64_t used{0};
  bool exhausted{false};
};

std::optional<std::uint64_t> predicted_edf_loss(
    const std::uint64_t now_ns, const std::uint64_t start_ns,
    const std::vector<DispatchCandidate>& candidates,
    const std::optional<std::size_t> forced_first,
    const std::vector<ReleaseForecast>& forecasts,
    const std::uint64_t guard_ns, PredictionStepBudget& step_budget) {
  SDV_PROFILE_SCOPE(Simulation);
  if (start_ns < now_ns || candidates.empty()) return std::nullopt;
  std::vector<PredictedJob> jobs;
  // Do not reserve from raw input sizes: charged pushes bound capacity by the
  // remaining prediction budget without making an allocator-size assumption.
  for (const auto& candidate : candidates) {
    if (!step_budget.charge()) return std::nullopt;
    jobs.push_back(PredictedJob{start_ns, candidate.deadline_ns,
                                candidate.estimated_cost_ns,
                                candidate.enqueue_order});
  }
  for (const auto& forecast : forecasts) {
    if (!step_budget.charge()) return std::nullopt;
    if (forecast.estimated_cost_ns == 0 ||
        forecast.deadline_ns < forecast.release_ns) {
      return std::nullopt;
    }
    jobs.push_back(PredictedJob{forecast.release_ns, forecast.deadline_ns,
                                forecast.estimated_cost_ns,
                                forecast.forecast_index});
  }

  std::uint64_t time_ns = start_ns;
  std::uint64_t loss_ns = 0;
  bool forced_first_pending = forced_first.has_value();
  std::size_t completed_count = 0;
  while (completed_count < jobs.size()) {
    if (!step_budget.charge()) return std::nullopt;
    std::optional<std::size_t> selected;
    if (forced_first_pending) {
      selected = forced_first;
      forced_first_pending = false;
    } else {
      if (!step_budget.charge_scan(jobs.size())) return std::nullopt;
      for (std::size_t index = 0; index < jobs.size(); ++index) {
        if (jobs[index].completed || jobs[index].release_ns > time_ns) {
          continue;
        }
        if (!selected.has_value() ||
            jobs[index].deadline_ns < jobs[*selected].deadline_ns ||
            (jobs[index].deadline_ns == jobs[*selected].deadline_ns &&
             jobs[index].enqueue_order < jobs[*selected].enqueue_order)) {
          selected = index;
        }
      }
    }
    if (!selected.has_value() || jobs[*selected].completed ||
        jobs[*selected].release_ns > time_ns) {
       std::optional<std::uint64_t> next_release;
       if (!step_budget.charge_scan(jobs.size())) return std::nullopt;
       for (const auto& job : jobs) {
         if (!job.completed && job.release_ns > time_ns &&
            (!next_release.has_value() || job.release_ns < *next_release)) {
          next_release = job.release_ns;
        }
      }
      if (!next_release.has_value()) return std::nullopt;
      time_ns = *next_release;
      continue;
    }
    const auto finish_ns = saturating_add(
        time_ns, saturating_add(jobs[*selected].cost_ns, guard_ns));
    if (finish_ns > jobs[*selected].deadline_ns) {
      loss_ns = saturating_add(loss_ns,
                               finish_ns - jobs[*selected].deadline_ns);
    }
    time_ns = finish_ns;
    jobs[*selected].completed = true;
    ++completed_count;
  }
  return saturating_add(loss_ns, start_ns - now_ns);
}

}

DispatchDecision select_release_aware(
    const SchedulingPolicy policy, const std::uint64_t now_ns,
    const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts,
    const ReleaseAwareOptions& options,
    const PolicyIntervention intervention) {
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
    if (intervention == PolicyIntervention::FixedGuardSuppressWait) {
      return {baseline, std::nullopt, forecasts_examined,
              PcasAction::WaitSuppressed, PcasFallbackReason::WaitDisabled};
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

DispatchDecision select_pcas(
    const std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts, const PcasOptions& options) {
  SDV_PROFILE_SCOPE(Policy);
  if (candidates.empty()) return {};
  std::size_t baseline;
  {
    SDV_PROFILE_SCOPE(Edf);
    baseline = edf_index(candidates);
  }
  PredictionStepBudget prediction_budget(options.prediction_step_budget);
  PcasWorkDiagnostics work;
  work.recorded = options.work_diagnostics;
  const auto make_decision = [&](const std::optional<std::size_t> selected,
                                 const std::optional<std::uint64_t> wake,
                                 const PcasAction action,
                                 const PcasFallbackReason reason,
                                 const std::size_t evaluated,
                                 const std::optional<std::uint64_t> execute_loss,
                                 const std::optional<std::uint64_t> alternative_loss,
                                 const std::optional<std::uint64_t> wait_loss,
                                 const std::uint64_t selected_loss) {
     DispatchDecision result{selected, wake, 0, action, reason, evaluated,
                             execute_loss.value_or(0), selected_loss};
    result.pcas_execute_loss_ns = execute_loss;
    result.pcas_alternative_loss_ns = alternative_loss;
    result.pcas_wait_loss_ns = wait_loss;
    result.pcas_prediction_steps = prediction_budget.used;
    result.pcas_prediction_step_budget = prediction_budget.limit;
    result.pcas_work = work;
    return result;
  };
  const auto fallback = [&](const PcasFallbackReason reason,
                            const std::size_t evaluated = 0) {
    return make_decision(baseline, std::nullopt, PcasAction::FallbackEdf,
                         reason, evaluated, std::nullopt, std::nullopt,
                          std::nullopt, 0);
  };
  for (const auto& candidate : candidates) {
    if (candidate.estimated_cost_ns == 0) {
      return fallback(PcasFallbackReason::LowConfidenceCost);
    }
  }
  if (options.intervention == PolicyIntervention::PcasNoCounterfactual) {
    if (options.counterfactual_budget == 0) {
      return fallback(PcasFallbackReason::BudgetExhausted);
    }
    return fallback(PcasFallbackReason::CounterfactualDisabled);
  }
  const auto baseline_finish = saturating_add(
      now_ns, saturating_add(candidates[baseline].estimated_cost_ns,
                             options.release_aware.guard_ns));
  std::optional<std::size_t> forced_defer;
  {
  SDV_PROFILE_SCOPE(ForcedDefer);
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    const auto defer_cap = saturating_add(
        candidates[index].deferred_since_ns, options.release_aware.max_defer_ns);
    if (defer_cap <= now_ns &&
        (!forced_defer.has_value() ||
         candidates[index].deferred_since_ns <
             candidates[*forced_defer].deferred_since_ns)) {
      forced_defer = index;
    }
  }
  }
  if (forced_defer.has_value()) {
    return make_decision(forced_defer, std::nullopt, PcasAction::ForcedDefer,
                         PcasFallbackReason::ConstraintUncertain, 0,
                         std::nullopt, std::nullopt, std::nullopt, 0);
  }
  const bool baseline_safe = baseline_finish <= candidates[baseline].deadline_ns;
  if (baseline_safe && forecasts.empty() &&
      options.intervention != PolicyIntervention::PcasNoRiskGate) {
    return make_decision(baseline, std::nullopt, PcasAction::EdfFastPath,
                         PcasFallbackReason::None, 0, std::nullopt,
                         std::nullopt, std::nullopt, 0);
  }
  if (forecasts.empty()) return fallback(PcasFallbackReason::MissingForecast);
  if (options.counterfactual_budget == 0 ||
      candidates.size() - 1 > options.counterfactual_budget) {
    return fallback(PcasFallbackReason::BudgetExhausted);
  }

  const auto horizon_end = saturating_add(now_ns, options.release_aware.lookahead_ns);
  const ReleaseForecast* threat = nullptr;
  std::uint64_t threat_latest_start = std::numeric_limits<std::uint64_t>::max();
  std::size_t forecasts_examined = 0;
  bool stale_forecast = false;
  bool uncertain_forecast = false;
  std::vector<ReleaseForecast> modeled_forecasts;
  {
  SDV_PROFILE_SCOPE(ForecastPreparation);
  for (const auto& forecast : forecasts) {
    // Forecast preparation is prediction work and must precede validation or
    // copying so configured forecast counts cannot bypass the shared cap.
    if (work.recorded) ++work.forecast_visits;
    if (!prediction_budget.charge()) {
      return fallback(PcasFallbackReason::BudgetExhausted, forecasts_examined);
    }
    if (work.recorded) ++work.forecast_charged;
    if (++forecasts_examined > options.counterfactual_budget) {
      return fallback(PcasFallbackReason::BudgetExhausted, forecasts_examined);
    }
    if (forecast.release_ns > horizon_end || forecast.release_ns <= now_ns) {
      continue;
    }
    if (!forecast.observed_at_ns.has_value() ||
        !forecast.confidence_milli.has_value() ||
        *forecast.observed_at_ns > now_ns ||
        *forecast.confidence_milli < options.minimum_confidence_milli) {
      uncertain_forecast = true;
      continue;
    }
    if (options.forecast_stale_after_ns == 0 ||
        now_ns > saturating_add(*forecast.observed_at_ns,
                                options.forecast_stale_after_ns)) {
      stale_forecast = true;
      continue;
    }
    if (forecast.estimated_cost_ns == 0 ||
        forecast.deadline_ns < forecast.release_ns) {
      uncertain_forecast = true;
      continue;
    }
    modeled_forecasts.push_back(forecast);
    {
    SDV_PROFILE_SCOPE(Risk);
    const auto latest_start = guarded_latest_start(
        forecast, options.release_aware.guard_ns);
    if (baseline_finish > latest_start &&
        (threat == nullptr || latest_start < threat_latest_start)) {
      threat = &forecast;
      threat_latest_start = latest_start;
    }
    }
  }
  }
  if (stale_forecast) {
    return fallback(PcasFallbackReason::ForecastStale, forecasts_examined);
  }
  if (uncertain_forecast) {
    return fallback(PcasFallbackReason::ForecastUncertain, forecasts_examined);
  }
  if (threat == nullptr && baseline_safe) {
    if (options.intervention == PolicyIntervention::PcasNoRiskGate) {
      return make_decision(baseline, std::nullopt, PcasAction::FallbackEdf,
                           PcasFallbackReason::RiskGateDisabled,
                           forecasts_examined, std::nullopt, std::nullopt,
                           std::nullopt, 0);
    }
    return make_decision(baseline, std::nullopt, PcasAction::EdfFastPath,
                         PcasFallbackReason::None, forecasts_examined,
                         std::nullopt, std::nullopt, std::nullopt, 0);
  }

  std::optional<std::size_t> alternative;
  std::size_t evaluated = 0;
  if (work.recorded) ++work.baseline_entries;
  const auto baseline_loss = predicted_edf_loss(
      now_ns, now_ns, candidates, baseline, modeled_forecasts,
      options.release_aware.guard_ns, prediction_budget);
  if (!baseline_loss.has_value()) {
    return fallback(prediction_budget.exhausted
                        ? PcasFallbackReason::BudgetExhausted
                        : PcasFallbackReason::ForecastUncertain,
                    forecasts_examined);
  }
  if (work.recorded) ++work.baseline_completions;
  const auto baseline_loss_value = *baseline_loss;
  std::optional<std::uint64_t> alternative_loss;
  for (std::size_t index = 0;
       index < candidates.size() &&
       options.intervention != PolicyIntervention::PcasNoAlternative; ++index) {
    ++evaluated;
    if (index == baseline) continue;
    if (work.recorded) {
      ++work.alternative_attempts;
      ++work.alternative_entries;
    }
    const auto candidate_loss = predicted_edf_loss(
        now_ns, now_ns, candidates, index, modeled_forecasts,
        options.release_aware.guard_ns, prediction_budget);
    if (!candidate_loss.has_value()) {
      return fallback(prediction_budget.exhausted
                          ? PcasFallbackReason::BudgetExhausted
                          : PcasFallbackReason::ForecastUncertain,
                      forecasts_examined);
    }
    if (work.recorded) ++work.alternative_completions;
    if (!alternative_loss.has_value() || *candidate_loss < *alternative_loss ||
        (*candidate_loss == *alternative_loss && alternative.has_value() &&
         candidates[index].enqueue_order <
               candidates[*alternative].enqueue_order)) {
      alternative = index;
      alternative_loss = *candidate_loss;
    }
  }
  const auto defer_cap = saturating_add(candidates[baseline].deferred_since_ns,
                                        options.release_aware.max_defer_ns);
  const auto wake = threat == nullptr
      ? std::optional<std::uint64_t>{}
      : std::optional<std::uint64_t>{std::min(defer_cap, threat->release_ns)};
  std::optional<std::uint64_t> wait_loss;
  if (wake.has_value() && *wake > now_ns) {
    if (work.recorded) ++work.wait_entries;
    wait_loss = predicted_edf_loss(
        now_ns, *wake, candidates, std::nullopt, modeled_forecasts,
        options.release_aware.guard_ns, prediction_budget);
    if (!wait_loss.has_value()) {
      return fallback(prediction_budget.exhausted
                          ? PcasFallbackReason::BudgetExhausted
                          : PcasFallbackReason::ForecastUncertain,
                      forecasts_examined);
    }
    if (work.recorded) ++work.wait_completions;
  }
  const bool alternative_wins = alternative_loss.has_value() &&
                                *alternative_loss < baseline_loss_value;
  if (alternative_wins &&
      (!wait_loss.has_value() || *alternative_loss <= *wait_loss)) {
    return make_decision(alternative, std::nullopt, PcasAction::Alternative,
                          PcasFallbackReason::None, evaluated, baseline_loss_value,
                         alternative_loss, wait_loss, *alternative_loss);
  }
  if (wait_loss.has_value() && *wait_loss < baseline_loss_value &&
      options.intervention != PolicyIntervention::PcasNoWait &&
      (!alternative_loss.has_value() || *wait_loss < *alternative_loss)) {
    const auto wait_reason =
        options.intervention == PolicyIntervention::PcasNoAlternative
            ? PcasFallbackReason::AlternativeDisabled
            : PcasFallbackReason::ConstraintUncertain;
    return make_decision(std::nullopt, wake, PcasAction::Wait,
                         wait_reason, evaluated,
                          baseline_loss_value, alternative_loss, wait_loss,
                         *wait_loss);
  }
  if (!wake.has_value() || *wake <= now_ns) {
    std::optional<std::size_t> forced;
    SDV_PROFILE_SCOPE(ForcedDefer);
    for (std::size_t index = 0; index < candidates.size(); ++index) {
      const auto cap = saturating_add(candidates[index].deferred_since_ns,
                                      options.release_aware.max_defer_ns);
      if (cap <= now_ns &&
          (!forced.has_value() || candidates[index].deferred_since_ns <
                                      candidates[*forced].deferred_since_ns)) {
        forced = index;
      }
    }
    if (forced.has_value()) {
      return make_decision(forced, std::nullopt, PcasAction::ForcedDefer,
                           PcasFallbackReason::ConstraintUncertain,
                            evaluated, baseline_loss_value, alternative_loss,
                            wait_loss, baseline_loss_value);
    }
  }
  const auto fallback_reason =
      options.intervention == PolicyIntervention::PcasNoWait
          ? PcasFallbackReason::WaitDisabled
          : options.intervention == PolicyIntervention::PcasNoAlternative
              ? PcasFallbackReason::AlternativeDisabled
              : PcasFallbackReason::ConstraintUncertain;
  return make_decision(baseline, std::nullopt, PcasAction::FallbackEdf,
                       fallback_reason, evaluated,
                        baseline_loss_value, alternative_loss, wait_loss,
                        baseline_loss_value);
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
    case SchedulingPolicy::Pcas:
      if (left.request.release.deadline_ns != right.request.release.deadline_ns) {
        return left.request.release.deadline_ns < right.request.release.deadline_ns;
      }
      return left.enqueue_order < right.enqueue_order;
  }
  return left.enqueue_order < right.enqueue_order;
}

DispatchDecision VehicleServiceFramework::next_dispatch(
    const std::uint64_t now_ns) {
  SDV_PROFILE_SCOPE(Dispatch);
  mts_temporal_pending_ = false;
  mts_temporal_require_reference_ = false;
  std::optional<std::size_t> earliest_expired;
  std::optional<std::uint64_t> earliest_ttl;
  {
  SDV_PROFILE_SCOPE(TtlScan);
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
  }
  if (earliest_expired.has_value()) {
    invalidate_mts_temporal_locked();
    return {*earliest_expired, std::nullopt};
  }

  if ((!options_.release_aware.has_value() && !options_.pcas.has_value()) ||
      stopping_) {
    auto selected = queue_.cbegin();
    for (auto current = std::next(queue_.cbegin()); current != queue_.cend();
         ++current) {
      if (precedes(*current, *selected)) selected = current;
    }
    return {static_cast<std::size_t>(std::distance(queue_.cbegin(), selected)),
            std::nullopt};
  }
  std::vector<DispatchCandidate> candidates;
  {
  SDV_PROFILE_SCOPE(QueueCopy);
  candidates.reserve(queue_.size());
  for (const auto& queued : queue_) {
    candidates.push_back(DispatchCandidate{
        queued.request.release.release_ns, queued.request.release.deadline_ns,
        queued.request.estimated_cost_ns, queued.enqueue_order,
        queued.request.actual_release_ns, queued.request.forecast_index});
  }
  }
  std::vector<ReleaseForecast> unseen_forecasts;
  {
  SDV_PROFILE_SCOPE(ForecastIndex);
  if (const auto threat = most_constrained_forecast(now_ns)) {
    unseen_forecasts.push_back(*threat);
  }
  }
  std::optional<DispatchDecision> certified;
  if (options_.policy == SchedulingPolicy::Pcas && options_.mts_eq_boundary &&
      !acceleration_exception_latched_) {
    certified = select_mts_temporal_locked(now_ns, candidates, unseen_forecasts);
    if (!certified && !mts_temporal_require_reference_) {
      certified = mts_eq::select_boundary(now_ns, candidates, unseen_forecasts,
                                          *options_.pcas);
    }
    if (certified && options_.mts_eq_level == MtsEqLevel::CertifiedBoundary) {
      const auto reference = select_pcas(now_ns, candidates, unseen_forecasts, *options_.pcas);
      if (!same_mts_decision(*certified, reference)) {
        invalidate_pcas_acceleration_locked(AccelerationException::Mismatch);
        certified.reset();
      } else {
        certified = reference;
      }
    }
    if (certified) {
      ++counts_.mts_eq_boundary_hits;
      if (certified->pcas_action == PcasAction::EdfFastPath) {
        ++counts_.mts_eq_fast_boundary_hits;
      }
    }
  }
  auto decision = certified ? *certified : options_.policy == SchedulingPolicy::Pcas
      ? select_pcas(now_ns, candidates, unseen_forecasts, *options_.pcas)
      : select_release_aware(options_.policy, now_ns, candidates,
                             unseen_forecasts, *options_.release_aware,
                             options_.intervention);
  if (!decision.selected_index.has_value() && earliest_ttl.has_value() &&
      (!decision.wake_ns.has_value() || *earliest_ttl < *decision.wake_ns)) {
    decision.wake_ns = earliest_ttl;
  }
  return decision;
}

}
