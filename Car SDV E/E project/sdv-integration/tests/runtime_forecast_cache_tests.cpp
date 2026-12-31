#include "sdv/runtime.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <chrono>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <vector>

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static std::optional<ReleaseForecast> query(VehicleServiceFramework& runtime,
                                               std::uint64_t now) {
    return runtime.most_constrained_forecast(now);
  }
  static void observe(VehicleServiceFramework& runtime, std::uint64_t index) {
    runtime.observe_forecast_locked(index);
  }
  static bool cached(const VehicleServiceFramework& runtime) {
    return runtime.forecast_query_cache_.has_value();
  }
  static std::uint64_t cached_last_query(const VehicleServiceFramework& runtime) {
    return runtime.forecast_query_cache_->last_query_ns;
  }
  static void reset(VehicleServiceFramework& runtime,
                    std::vector<ReleaseForecast> forecasts) {
    runtime.options_.release_forecasts = std::move(forecasts);
    runtime.initialize_release_forecasts();
  }
  static void queue(VehicleServiceFramework& runtime, RuntimeRequest request) {
    runtime.queue_.push_back({std::move(request), {}, runtime.queue_.size()});
  }
  static DispatchDecision decision(VehicleServiceFramework& runtime,
                                   std::uint64_t now) {
    return runtime.next_dispatch(now);
  }
  static void inject_failure(VehicleServiceFramework& runtime, std::size_t step) {
    runtime.optional_setup_failure_step_ = step;
  }
  static void mark_reference_unready(VehicleServiceFramework& runtime) {
    runtime.release_forecast_index_ready_ = false;
  }
  static void inject_reference_failure(VehicleServiceFramework& runtime) {
    runtime.reference_setup_failure_injected_ = true;
  }
  static void set_seen_capacity(VehicleServiceFramework& runtime, std::size_t limit) {
    runtime.seen_job_capacity_ = limit;
  }
  static bool observed(const VehicleServiceFramework& runtime, std::uint64_t index) {
    const auto found = runtime.release_forecast_positions_.find(index);
    return found != runtime.release_forecast_positions_.end() &&
        !runtime.forecast_actual_observed_.empty() &&
        runtime.forecast_actual_observed_[found->second];
  }
  static bool active(const VehicleServiceFramework& runtime, std::uint64_t index) {
    const auto found = runtime.release_forecast_positions_.find(index);
    return found != runtime.release_forecast_positions_.end() &&
        runtime.release_forecast_tree_[runtime.release_forecast_tree_leaves_ + found->second] !=
            std::numeric_limits<std::size_t>::max();
  }
};
}

namespace {
using namespace zonalsdv::sdv;
using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using Access = ForecastIndexTestAccess;
int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
  }
}

bool same_forecast(const std::optional<ReleaseForecast>& left,
                   const std::optional<ReleaseForecast>& right) {
  if (left.has_value() != right.has_value()) return false;
  if (!left) return true;
  return left->release_ns == right->release_ns &&
      left->deadline_ns == right->deadline_ns &&
      left->estimated_cost_ns == right->estimated_cost_ns &&
      left->forecast_index == right->forecast_index &&
      left->id.task_id == right->id.task_id &&
      left->id.run_id == right->id.run_id &&
      left->id.sequence == right->id.sequence &&
      left->observed_at_ns == right->observed_at_ns &&
      left->confidence_milli == right->confidence_milli;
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
      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget;
}

bool same_work(const PcasWorkDiagnostics& left, const PcasWorkDiagnostics& right) {
  return left.recorded == right.recorded && left.forecast_visits == right.forecast_visits &&
      left.forecast_charged == right.forecast_charged &&
      left.alternative_attempts == right.alternative_attempts &&
      left.baseline_entries == right.baseline_entries &&
      left.baseline_completions == right.baseline_completions &&
      left.alternative_entries == right.alternative_entries &&
      left.alternative_completions == right.alternative_completions &&
      left.wait_entries == right.wait_entries && left.wait_completions == right.wait_completions;
}

bool same_legacy_counts(const RuntimeCounts& left, const RuntimeCounts& right) {
  return left.released == right.released && left.completed_on_time == right.completed_on_time &&
      left.late == right.late && left.dropped == right.dropped &&
      left.queue_full == right.queue_full && left.expired_before_work == right.expired_before_work &&
      left.expired_after_work == right.expired_after_work &&
      left.unfinished_after_drain == right.unfinished_after_drain &&
      left.capacity_reached == right.capacity_reached && left.handler_failures == right.handler_failures &&
      left.result_fresh_valid == right.result_fresh_valid &&
      left.result_fresh_stale == right.result_fresh_stale &&
      left.result_fresh_unknown == right.result_fresh_unknown &&
      left.deadline_miss_count == right.deadline_miss_count && left.trace_dropped == right.trace_dropped &&
      left.dispatch_telemetry_dropped == right.dispatch_telemetry_dropped &&
      left.no_ready_idle_telemetry_dropped == right.no_ready_idle_telemetry_dropped &&
      left.dispatch_clock_unavailable == right.dispatch_clock_unavailable &&
      left.no_ready_idle_clock_unavailable == right.no_ready_idle_clock_unavailable &&
      left.clock_failed == right.clock_failed;
}

void work_diagnostic_tests() {
  const std::vector<DispatchCandidate> candidates{
      {0, 100, 80, 0, 0, 0}, {0, 200, 10, 1, 0, 1}};
  const std::vector<ReleaseForecast> forecasts{
      {10, 30, 10, 9, {"future", 0, "run"}, 0, 1000}};
  PcasOptions measured{ReleaseAwareOptions{1000, 0, 0, 1000}, 10, 1000};
  measured.work_diagnostics = true;
  auto unmeasured = measured;
  unmeasured.work_diagnostics = false;
  bool baseline_aborted = false;
  bool alternative_aborted = false;
  bool wait_aborted = false;
  bool all_completed = false;
  for (std::uint64_t budget = 0; budget < 200; ++budget) {
    measured.prediction_step_budget = budget;
    unmeasured.prediction_step_budget = budget;
    const auto observed = select_pcas(0, candidates, forecasts, measured);
    const auto reference = select_pcas(0, candidates, forecasts, unmeasured);
    const auto& work = observed.pcas_work;
    check(same_decision(observed, reference) && !reference.pcas_work.recorded && work.recorded,
          "diagnostics preserve every legacy decision field");
    check(work.forecast_visits == 1 && work.forecast_charged == (budget == 0 ? 0 : 1) &&
              work.alternative_attempts == work.alternative_entries &&
              work.baseline_completions <= work.baseline_entries &&
              work.alternative_completions <= work.alternative_entries &&
              work.wait_completions <= work.wait_entries,
          "diagnostic counters retain exact work denominators");
    baseline_aborted |= work.baseline_entries > work.baseline_completions;
    alternative_aborted |= work.alternative_entries > work.alternative_completions;
    wait_aborted |= work.wait_entries > work.wait_completions;
    all_completed |= work.baseline_completions == 1 &&
                     work.alternative_completions == 1 && work.wait_completions == 1;
  }
  check(baseline_aborted && alternative_aborted && wait_aborted && all_completed,
        "budget sweep covers aborted and completed simulations for all outcomes");

  measured.prediction_step_budget = 1000;
  for (auto intervention : {PolicyIntervention::PcasNoCounterfactual,
                            PolicyIntervention::PcasNoRiskGate,
                            PolicyIntervention::PcasNoAlternative,
                            PolicyIntervention::PcasNoWait}) {
    measured.intervention = intervention;
    unmeasured = measured;
    unmeasured.work_diagnostics = false;
    const auto observed = select_pcas(0, candidates, forecasts, measured);
    const auto reference = select_pcas(0, candidates, forecasts, unmeasured);
    check(same_decision(observed, reference) && observed.pcas_work.recorded,
          "diagnostics preserve each policy intervention");
    if (intervention == PolicyIntervention::PcasNoCounterfactual) {
      check(observed.pcas_work.forecast_visits == 0 && observed.pcas_work.baseline_entries == 0,
            "disabled counterfactual records no forecast or simulation work");
    }
    if (intervention == PolicyIntervention::PcasNoAlternative) {
      check(observed.pcas_work.alternative_attempts == 0,
            "disabled alternative records zero candidate attempts");
    }
  }
  measured.intervention = PolicyIntervention::None;
  auto stale = forecasts;
  stale[0].observed_at_ns = std::nullopt;
  const auto uncertain = select_pcas(0, candidates, stale, measured);
  check(uncertain.pcas_fallback_reason == PcasFallbackReason::ForecastUncertain &&
            uncertain.pcas_work.forecast_visits == 1 && uncertain.pcas_work.forecast_charged == 1 &&
            uncertain.pcas_work.baseline_entries == 0,
        "uncertain forecast retains preparation count and zero simulation entries");
  const auto missing = select_pcas(0, candidates, {}, measured);
  check(missing.pcas_work.forecast_visits == 0 && missing.pcas_work.baseline_entries == 0,
        "empty forecast input records zero work");
  auto capped = measured;
  capped.counterfactual_budget = 1;
  const std::vector<ReleaseForecast> two_forecasts{
      forecasts.front(), {11, 31, 10, 10, {"other", 0, "run"}, 0, 1000}};
  const auto forecast_cap = select_pcas(0, {candidates.front()}, two_forecasts, capped);
  check(forecast_cap.pcas_fallback_reason == PcasFallbackReason::BudgetExhausted &&
            forecast_cap.pcas_work.forecast_visits == 2 &&
            forecast_cap.pcas_work.forecast_charged == 2 &&
            forecast_cap.pcas_work.baseline_entries == 0,
        "forecast count cap retains the charged triggering visit");
  capped.counterfactual_budget = 0;
  const auto candidate_cap = select_pcas(0, candidates, forecasts, capped);
  check(candidate_cap.pcas_fallback_reason == PcasFallbackReason::BudgetExhausted &&
            candidate_cap.pcas_work.forecast_visits == 0 &&
            candidate_cap.pcas_work.alternative_attempts == 0,
        "preparation skipped by candidate cap records zero work");
  auto stale_forecast = forecasts;
  stale_forecast[0].release_ns = 50;
  stale_forecast[0].deadline_ns = 70;
  measured.forecast_stale_after_ns = 10;
  const auto stale_result = select_pcas(40, candidates, stale_forecast, measured);
  check(stale_result.pcas_fallback_reason == PcasFallbackReason::ForecastStale &&
            stale_result.pcas_work.forecast_visits == 1 &&
            stale_result.pcas_work.baseline_entries == 0,
        "stale fallback records forecast work without simulations");
  const auto fast = select_pcas(0, {{0, 200, 1, 0, 0, 0}}, {}, measured);
  check(fast.pcas_action == PcasAction::EdfFastPath && fast.pcas_work.recorded &&
            fast.pcas_work.forecast_visits == 0 && fast.pcas_work.baseline_entries == 0,
        "empty-forecast EDF fast path records zero work");
  const auto missing_unsafe = select_pcas(0, {{0, 1, 80, 0, 0, 0}}, {}, measured);
  check(missing_unsafe.pcas_fallback_reason == PcasFallbackReason::MissingForecast &&
            missing_unsafe.pcas_work.forecast_visits == 0,
        "unsafe missing forecast fallback records zero forecast visits");
  const auto low_cost = select_pcas(0, {{0, 200, 0, 0, 0, 0}}, forecasts, measured);
  check(low_cost.pcas_fallback_reason == PcasFallbackReason::LowConfidenceCost &&
            low_cost.pcas_work.forecast_visits == 0,
        "low-cost fallback precedes forecast preparation");
  auto forced_options = measured;
  forced_options.release_aware.max_defer_ns = 10;
  const auto forced = select_pcas(10, {{0, 200, 5, 0, 0, 0}}, forecasts, forced_options);
  check(forced.pcas_action == PcasAction::ForcedDefer &&
            forced.pcas_work.forecast_visits == 0 && forced.pcas_work.baseline_entries == 0,
        "forced defer records no preparation or simulation work");
  auto past = forecasts;
  past[0].release_ns = 9;
  const auto past_result = select_pcas(10, {{0, 200, 5, 0, 0, 0}}, past, measured);
  check(past_result.pcas_action == PcasAction::EdfFastPath &&
            past_result.pcas_work.forecast_visits == 1 &&
            past_result.pcas_work.forecast_charged == 1 &&
            past_result.pcas_work.baseline_entries == 0,
        "past forecast visit is charged without creating a modeled future job");
}

RuntimeOptions options(bool enabled, std::vector<ReleaseForecast> forecasts,
                       std::uint64_t budget = 1000) {
  RuntimeOptions result;
  result.policy = SchedulingPolicy::Pcas;
  result.pcas = PcasOptions{ReleaseAwareOptions{30, 20, 2, 200}, 10, 40,
                            1000, PolicyIntervention::None, budget};
  result.release_forecasts = std::move(forecasts);
  result.pcas_forecast_query_cache = enabled;
  return result;
}

std::vector<ReleaseForecast> records() {
  return {{100, 160, 10, 9, {"a", 0, "run"}, 80, 1000},
          {110, 150, 20, 2, {"b", 0, "run"}, 80, 1000},
          {110, 150, 20, 7, {"a", 1, "run"}, 10, 900},
          {135, 180, 8, 4, {"b", 1, "run"}, 80, 1000},
          {210, 250, 15, 1, {"a", 2, "run"}, std::nullopt, std::nullopt}};
}

std::vector<ReleaseForecast> trusted_records() {
  auto forecasts = records();
  for (auto& forecast : forecasts) {
    forecast.observed_at_ns = 0;
    forecast.confidence_milli = 1000;
  }
  return forecasts;
}

void compare_query(VehicleServiceFramework& reference,
                   VehicleServiceFramework& cached, std::uint64_t now) {
  check(same_forecast(Access::query(reference, now), Access::query(cached, now)),
        "forecast identity and original metadata differ");
}

void legacy_counts_aggregate_test() {
  const RuntimeCounts counts{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
                             15, 16, 17, 18, 19, true};
  check(counts.released == 1 && counts.completed_on_time == 2 && counts.late == 3 &&
            counts.dropped == 4 && counts.queue_full == 5 &&
            counts.expired_before_work == 6 && counts.expired_after_work == 7 &&
            counts.unfinished_after_drain == 8 && counts.capacity_reached == 9 &&
            counts.handler_failures == 10 && counts.result_fresh_valid == 11 &&
            counts.result_fresh_stale == 12 && counts.result_fresh_unknown == 13 &&
            counts.deadline_miss_count == 14 && counts.trace_dropped == 15 &&
            counts.dispatch_telemetry_dropped == 16 &&
            counts.no_ready_idle_telemetry_dropped == 17 &&
            counts.dispatch_clock_unavailable == 18 &&
            counts.no_ready_idle_clock_unavailable == 19 && counts.clock_failed &&
            counts.forecast_cache_hits == 0 && counts.forecast_cache_misses == 0 &&
            counts.forecast_cache_fallbacks == 0 &&
            counts.forecast_cache_invalidations == 0 &&
            counts.forecast_cache_clock_regressions == 0,
        "legacy positional RuntimeCounts aggregate retains its field mapping");
}

void optional_setup_tests() {
  const std::vector<ReleaseForecast> forecasts{
      {90, 200, 5, 0, {"ready", 0, "run"}, 80, 1000},
      {110, 130, 10, 1, {"future", 0, "run"}, 80, 1000},
      {115, 145, 10, 2, {"later", 0, "run"}, 80, 1000}};
  const std::vector<PeriodicForecastDescriptor> descriptors{
      {"ready", "run", 90, 50, 110, 1, 1, 5},
      {"future", "run", 110, 50, 20, 1, 1, 10},
      {"later", "run", 115, 50, 30, 1, 1, 10}};
  for (bool use_static : {false, true}) {
    for (bool use_incremental : {false, true}) {
      auto config = options(false, forecasts);
      config.pcas_static_periodic_metadata = use_static;
      config.pcas_incremental_periodic_index = use_incremental;
      config.periodic_forecast_descriptors = descriptors;
      VehicleServiceFramework runtime(config);
      const auto counts = runtime.counts();
      check(counts.static_metadata_values_prepared == (use_static ? forecasts.size() : 0) &&
                counts.incremental_index_nodes_prepared == (use_incremental ? forecasts.size() : 0),
            "disabled optional arm performs no arm-specific construction");
    }
  }
  for (std::size_t step : {1U, 2U, 3U, 4U}) {
    auto config = options(false, {});
    config.pcas_static_periodic_metadata = true;
    config.pcas_incremental_periodic_index = true;
    config.monotonic_clock = [] { return 100; };
    VehicleServiceFramework runtime(config);
    check(runtime.register_service("service", [](const RuntimeRequest&) {}) &&
              runtime.start_paused(), "allocation-failure runtime starts paused");
    Access::inject_failure(runtime, step);
    check(runtime.configure_release_forecasts(forecasts, descriptors),
          "optional allocation failure preserves reference configuration");
    const auto initial = runtime.counts();
    check(initial.optional_metadata_allocation_failures == 1 &&
              initial.static_metadata_builds == (step == 4 ? 1 : 0) &&
              initial.incremental_index_builds == (step == 4 ? 1 : 0),
          "optional allocation failure retains truthful setup counters");
    const auto selected = Access::query(runtime, 100);
    check(selected && selected->forecast_index == 1 &&
              runtime.counts().incremental_index_fallbacks == 1 &&
              (step != 4 || runtime.counts().acceleration_exception_metadata == 1),
          "reference tree finds constrained forecast after optional failure");
    check(runtime.release_workers(), "reference fallback workers can be released");
    const RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 90, 200, std::nullopt},
                                 100, 0, 5, 0};
    const auto admitted = runtime.dispatch_same_release_batch({{"service", request}});
    check(admitted == std::vector<DispatchResult>{DispatchResult::Accepted} &&
              runtime.wait_idle(std::chrono::seconds{2}) &&
              runtime.terminal_outcomes().size() == 1,
          "reference fallback admits and completes work after optional failure");
    runtime.stop();
  }
  VehicleServiceFramework incomplete(options(false, {}));
  check(incomplete.start_paused() &&
            incomplete.configure_release_forecasts(forecasts, descriptors),
        "incomplete reference guard fixture configures");
  Access::mark_reference_unready(incomplete);
  check(!incomplete.release_workers(),
        "workers cannot be released with an incomplete reference index");
  incomplete.stop();
  check(!incomplete.start() && !incomplete.start_paused(),
        "stop then ordinary or paused restart rejects incomplete index");

  VehicleServiceFramework failed_configuration(options(false, {}));
  check(failed_configuration.start_paused(), "reference-failure fixture starts paused");
  Access::inject_reference_failure(failed_configuration);
  bool reference_failed = false;
  try {
    static_cast<void>(failed_configuration.configure_release_forecasts(forecasts, descriptors));
  } catch (const std::bad_alloc&) {
    reference_failed = true;
  }
  check(reference_failed && !failed_configuration.release_workers(),
        "reference allocation failure blocks worker release");
  failed_configuration.stop();
  check(!failed_configuration.start() && !failed_configuration.start_paused(),
        "failed reference configuration remains closed after stop and restart");
}

void deterministic_wait_test() {
 for (bool cache_enabled : {false, true}) {
  for (bool static_enabled : {false, true}) {
   for (bool incremental_enabled : {false, true}) {
  for (bool ttl_enabled : {false, true}) {
    const std::vector<ReleaseForecast> forecasts{
        {110, 130, 10, 7, {"future", 0, "run"}, 90, 1000}};
    auto reference_options = options(false, forecasts);
    auto cached_options = options(cache_enabled, forecasts);
    cached_options.pcas_static_periodic_metadata = static_enabled;
    cached_options.pcas_incremental_periodic_index = incremental_enabled;
    cached_options.periodic_forecast_descriptors = {
        {"future", "run", 110, 50, 20, 1, 1, 10}};
    reference_options.pcas->release_aware = {1000, 0, 0, 1000};
    cached_options.pcas->release_aware = {1000, 0, 0, 1000};
    VehicleServiceFramework reference(reference_options);
    VehicleServiceFramework cached(cached_options);
    const auto ttl = ttl_enabled ? std::optional<std::uint64_t>{105} : std::nullopt;
    RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 100, 200, ttl},
                           100, 0, 80, 0};
    Access::queue(reference, request);
    Access::queue(cached, request);
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
      const auto left = Access::decision(reference, 100);
      const auto right = Access::decision(cached, 100);
      check(same_decision(left, right) && left.pcas_action == PcasAction::Wait &&
                !left.selected_index && left.wake_ns == (ttl_enabled ? 105 : 110),
            "controlled-clock WAIT and TTL boundary match every decision field");
    }
    check(cached.counts().forecast_cache_hits == (cache_enabled ? 1 : 0) &&
              cached.counts().static_metadata_builds == (static_enabled ? 1 : 0) &&
              cached.counts().incremental_index_builds == (incremental_enabled ? 1 : 0),
          "controlled-clock WAIT uses requested independently enabled arms");
    Access::observe(reference, 7);
    Access::observe(cached, 7);
    const auto left = Access::decision(reference, 101);
    const auto right = Access::decision(cached, 101);
    check(same_decision(left, right) && left.selected_index == 0,
          "controlled-clock selected decision matches after forecast observation");
  }
   }
  }
 }
}

void boundary_and_mutation_tests() {
  auto reference_options = options(false, trusted_records());
  auto cached_options = options(true, trusted_records());
  reference_options.pcas->forecast_stale_after_ns = 1000;
  cached_options.pcas->forecast_stale_after_ns = 1000;
  reference_options.pcas->release_aware.release_jitter_ns = 1000;
  cached_options.pcas->release_aware.release_jitter_ns = 1000;
  VehicleServiceFramework reference(reference_options);
  VehicleServiceFramework cached(cached_options);
  compare_query(reference, cached, 80);
  check(Access::cached(cached), "initial query caches a finite record");
  compare_query(reference, cached, 81);
  check(Access::cached(cached) && Access::cached_last_query(cached) == 81 &&
            cached.counts().forecast_cache_hits == 1 &&
            cached.counts().forecast_cache_misses == 1,
        "query reuses cache inside validity interval");
  for (auto now : {80ULL, 81ULL, 85ULL, 89ULL, 90ULL, 95ULL, 100ULL,
                   105ULL, 109ULL, 110ULL, 111ULL, 115ULL}) {
    compare_query(reference, cached, now);
  }
  check(Access::cached(cached), "cache populated for reusable interval");
  Access::observe(reference, 7);
  Access::observe(cached, 7);
  check(!Access::cached(cached), "non-selected observation invalidates cache");
  compare_query(reference, cached, 115);
  Access::observe(reference, 2);
  Access::observe(cached, 2);
  check(!Access::cached(cached), "selected observation invalidates cache");
  for (auto now : {115ULL, 116ULL, 119ULL, 120ULL, 125ULL, 130ULL,
                   135ULL, 140ULL, 200ULL, 250ULL, 100ULL}) {
    compare_query(reference, cached, now);
  }
  Access::reset(reference, trusted_records());
  Access::reset(cached, trusted_records());
  check(!Access::cached(cached), "reinitialization clears cache");
  compare_query(reference, cached, 85);
  compare_query(reference, cached, 86);
  const auto previous_regressions = cached.counts().forecast_cache_clock_regressions;
  compare_query(reference, cached, 85);
  check(cached.counts().forecast_cache_clock_regressions == previous_regressions + 1,
        "clock regression enters reference fallback");
  Access::observe(reference, 999);
  Access::observe(cached, 999);
  compare_query(reference, cached, 86);
}

void decision_tests() {
  for (auto budget : {0ULL, 1ULL, 3ULL, 1000ULL}) {
    VehicleServiceFramework reference(options(false, records(), budget));
    VehicleServiceFramework cached(options(true, records(), budget));
    RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 1, 200, 118},
                           1, 0, 35, 100};
    Access::queue(reference, request);
    Access::queue(cached, request);
    for (std::uint64_t now = 80; now < 125; ++now) {
      check(same_decision(Access::decision(reference, now),
                          Access::decision(cached, now)),
            "dispatch decision, TTL or logical budget differs");
    }
  }
}

void randomized_tests() {
  std::uint64_t random = 123456789;
  std::uint64_t regressions = 0;
  std::uint64_t total_hits = 0;
  std::uint64_t total_invalidations = 0;
  std::uint64_t total_exceptions = 0;
  const auto next = [&random]() {
    random = random * 6364136223846793005ULL + 1442695040888963407ULL;
    return random;
  };
  for (unsigned trial = 0; trial < 200; ++trial) {
    std::vector<ReleaseForecast> forecasts;
    for (std::uint64_t index = 0; index < 30; ++index) {
      const auto release = 100 + index * 3;
      forecasts.push_back({release, release + 200 + (next() >> 32) % 80, 5, index,
                           {"task", index, "run"}, 0, 1000});
    }
    auto reference_options = options(false, forecasts);
    auto cached_options = options(true, forecasts);
    reference_options.pcas->forecast_stale_after_ns = 10000;
    cached_options.pcas->forecast_stale_after_ns = 10000;
    reference_options.pcas->release_aware = {100, 10000, 2, 10000};
    cached_options.pcas->release_aware = reference_options.pcas->release_aware;
    reference_options.pcas->work_diagnostics = true;
    cached_options.pcas->work_diagnostics = true;
    VehicleServiceFramework reference(reference_options);
    VehicleServiceFramework cached(cached_options);
    const RuntimeRequest probe{JobRelease{JobId{"probe", 0, "run"}, 1, 1000, std::nullopt},
                               1, 0, 10, 999};
    Access::queue(reference, probe);
    Access::queue(cached, probe);
    std::uint64_t now = 100;
    compare_query(reference, cached, now);
    const auto before_mutation = cached.counts();
    Access::observe(reference, 1);
    Access::observe(cached, 1);
    compare_query(reference, cached, now);
    compare_query(reference, cached, now);
    const auto after_mutation = cached.counts();
    check(after_mutation.forecast_cache_invalidations == before_mutation.forecast_cache_invalidations + 1 &&
              after_mutation.forecast_cache_hits > before_mutation.forecast_cache_hits,
          "randomized cache exercises a real invalidation and post-mutation hit");
    for (unsigned step = 0; step < 250; ++step) {
      const auto operation = (next() >> 32) % 10;
      if (operation == 0) {
        const auto index = 1 + (next() >> 32) % 34;
        Access::observe(reference, index);
        Access::observe(cached, index);
      } else {
        const auto previous = now;
        now = operation == 1 ? (next() >> 32) % 181 :
            std::min<std::uint64_t>(180, now + (next() >> 32) % 4);
        if (now < previous) ++regressions;
        compare_query(reference, cached, now);
        const auto left = Access::decision(reference, now);
        const auto right = Access::decision(cached, now);
        check(same_decision(left, right) && same_work(left.pcas_work, right.pcas_work),
              "trusted randomized cache decisions match reference after mutations");
      }
    }
    const auto counts = cached.counts();
    total_hits += counts.forecast_cache_hits;
    total_invalidations += counts.forecast_cache_invalidations;
    total_exceptions += counts.acceleration_exception_transitions;
    check(counts.acceleration_exception_transitions == 0 &&
              counts.forecast_cache_hits >= 10 && counts.forecast_cache_invalidations > 0,
          "trusted randomized cache remains active with nontrivial hits and mutations");
  }
  check(regressions > 0, "randomized workload exercises clock regression");
  std::cout << "trusted_cache_trials=200 hits=" << total_hits
            << " invalidations=" << total_invalidations
            << " exception_transitions=" << total_exceptions << '\n';
}

void uncertainty_and_budget_tests() {
  for (unsigned scenario = 0; scenario < 3; ++scenario) {
    std::vector<ReleaseForecast> forecasts{
        {120, 135, 5, 2, {"future", 0, "run"},
         scenario == 1 ? std::optional<std::uint64_t>{} : std::optional<std::uint64_t>{scenario == 0 ? 1ULL : 90ULL},
         scenario == 1 ? std::optional<std::uint16_t>{} : std::optional<std::uint16_t>{1000}}};
    auto reference_options = options(false, forecasts, scenario == 2 ? 1 : 1000);
    auto cached_options = options(true, forecasts, scenario == 2 ? 1 : 1000);
    VehicleServiceFramework reference(reference_options);
    VehicleServiceFramework cached(cached_options);
    for (std::uint64_t index = 0; index < 2; ++index) {
      RuntimeRequest request{JobRelease{JobId{"ready", index, "run"}, 90,
                                        110 + index, std::nullopt}, 90, 0, 20, index};
      Access::queue(reference, request);
      Access::queue(cached, request);
    }
    const auto expected = scenario == 0 ? PcasFallbackReason::ForecastStale :
        scenario == 1 ? PcasFallbackReason::ForecastUncertain : PcasFallbackReason::BudgetExhausted;
    for (auto now : {100ULL, 101ULL}) {
      const auto left = Access::decision(reference, now);
      const auto right = Access::decision(cached, now);
      check(same_decision(left, right) && left.pcas_fallback_reason == expected,
            "multi-ready uncertainty or budget decision differs");
    }
    check(scenario == 2 ? cached.counts().forecast_cache_hits > 0
                        : cached.counts().forecast_cache_hits == 0 &&
                              cached.counts().acceleration_exception_metadata == 1,
          "uncertain forecasts use reference; valid budget fixture exercises cache");
  }
}

void saturation_tests() {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  std::vector<ReleaseForecast> forecasts{
      {maximum - 20, maximum - 1, 5, 3, {"a", 0, "run"}, maximum - 60, 1000},
      {maximum - 10, maximum, 5, 5, {"b", 0, "run"}, maximum - 60, 1000}};
  VehicleServiceFramework reference(options(false, forecasts));
  VehicleServiceFramework cached(options(true, forecasts));
  for (auto now = maximum - 55; now < maximum; ++now) {
    compare_query(reference, cached, now);
  }
  compare_query(reference, cached, maximum);
}

void periodic_saturation_tests() {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  const std::vector<ReleaseForecast> valid{
      {maximum - 20, maximum - 1, 5, 3, {"a", 0, "run"}, maximum - 60, 1000},
      {maximum - 10, maximum, 5, 5, {"b", 0, "run"}, maximum - 60, 1000}};
  const std::vector<PeriodicForecastDescriptor> valid_descriptors{
      {"a", "run", maximum - 20, 50, 19, 1, 1, 5},
      {"b", "run", maximum - 10, 50, 10, 1, 1, 5}};
  const std::vector<ReleaseForecast> overflowing{
      {maximum - 5, maximum - 4, 1, 10, {"x", 0, "run"}, maximum - 60, 1000},
      {maximum - 1, maximum, 1, 11, {"x", 1, "run"}, maximum - 60, 1000}};
  const std::vector<PeriodicForecastDescriptor> overflow_descriptors{
      {"x", "run", maximum - 5, 10, 1, 1, 2, 1}};
  for (bool cache : {false, true}) {
    for (bool static_enabled : {false, true}) {
      for (bool incremental : {false, true}) {
        for (bool valid_metadata : {false, true}) {
          const auto& forecasts = valid_metadata ? valid : overflowing;
          auto config = options(cache, forecasts);
          config.pcas->forecast_stale_after_ns = 1000;
          config.pcas_static_periodic_metadata = static_enabled;
          config.pcas_incremental_periodic_index = incremental;
          config.periodic_forecast_descriptors = valid_metadata ? valid_descriptors : overflow_descriptors;
          auto reference_config = options(false, forecasts);
          reference_config.pcas->forecast_stale_after_ns = 1000;
          VehicleServiceFramework reference(reference_config);
          VehicleServiceFramework accelerated(config);
          RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, maximum - 60,
                                            maximum, maximum - 2},
                                 maximum - 60, 0, 5, 100};
          Access::queue(reference, request);
          Access::queue(accelerated, request);
          check(accelerated.counts().static_metadata_builds == (valid_metadata && static_enabled ? 1 : 0) &&
                    accelerated.counts().incremental_index_builds == (valid_metadata && incremental ? 1 : 0),
                "saturated descriptors activate only when finite arithmetic is valid");
          for (auto now = maximum - 55; now < maximum; ++now) {
            compare_query(reference, accelerated, now);
            check(same_decision(Access::decision(reference, now),
                                Access::decision(accelerated, now)),
                  "saturated periodic decision and TTL match reference");
          }
          compare_query(reference, accelerated, maximum);
          check(same_decision(Access::decision(reference, maximum),
                              Access::decision(accelerated, maximum)),
                "maximum-clock periodic decision and TTL match reference");
          const auto counts = accelerated.counts();
          if (!valid_metadata && incremental) {
            check(counts.incremental_index_fallbacks > 0 && counts.incremental_index_queries == 0,
                  "overflowing periodic descriptor uses reference index");
          }
        }
      }
    }
  }
}

void static_periodic_tests() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 180, 10, 9, {"a", 0, "run"}, 0, 1000},
      {100, 180, 10, 3, {"a", 1, "run"}, 0, 1000},
      {120, 170, 15, 8, {"b", 0, "run"}, 0, 1000},
      {150, 230, 10, 1, {"a", 2, "run"}, 0, 1000},
      {160, 210, 15, 2, {"b", 1, "run"}, 0, 1000}};
  const std::vector<PeriodicForecastDescriptor> descriptors{
      {"a", "run", 100, 50, 80, 2, 3, 10},
      {"b", "run", 120, 40, 50, 1, 2, 15}};
  for (bool cache_enabled : {false, true}) {
    for (unsigned scenario = 0; scenario < 9; ++scenario) {
      auto original_options = options(cache_enabled, forecasts);
      original_options.pcas->forecast_stale_after_ns = 1000;
      original_options.pcas->release_aware.release_jitter_ns = 1000;
      auto static_options = original_options;
      static_options.pcas_static_periodic_metadata = true;
      static_options.periodic_forecast_descriptors = descriptors;
      auto& altered = static_options.periodic_forecast_descriptors[0];
      if (scenario == 1) ++altered.period_ns;
      if (scenario == 2) ++altered.first_release_ns;
      if (scenario == 3) altered.burst_size = 1;
      if (scenario == 4) --altered.count;
      if (scenario == 5) altered.run_id = "other";
      if (scenario == 6) ++altered.estimated_cost_ns;
      if (scenario == 7) static_options.periodic_forecast_descriptors.clear();
      if (scenario == 8) ++altered.relative_deadline_ns;
      VehicleServiceFramework reference(original_options);
      VehicleServiceFramework accelerated(static_options);
      check(accelerated.counts().static_metadata_builds == (scenario == 0 ? 1 : 0),
            "periodic descriptor validation activation or fallback");
      RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 1, 300, 175},
                             1, 0, 40, 100};
      Access::queue(reference, request);
      Access::queue(accelerated, request);
      for (auto now : {70ULL, 71ULL, 80ULL, 90ULL, 99ULL, 100ULL, 101ULL,
                       110ULL, 119ULL, 120ULL, 135ULL, 149ULL, 150ULL,
                       159ULL, 160ULL, 174ULL, 175ULL, 250ULL, 100ULL}) {
        compare_query(reference, accelerated, now);
        check(same_decision(Access::decision(reference, now),
                            Access::decision(accelerated, now)),
              "static periodic decisions and prediction budget match reference");
        if (now == 101) {
          Access::observe(reference, 3);
          Access::observe(accelerated, 3);
        }
      }
      const auto counts = accelerated.counts();
      check(scenario == 0 ? counts.static_metadata_queries > 0 &&
                                counts.static_metadata_fallbacks == 0
                          : counts.static_metadata_queries == 0 &&
                                counts.static_metadata_fallbacks > 0,
            "periodic query counters prove activation or reference fallback");
    }
  }
  auto config = options(false, {});
  config.pcas_static_periodic_metadata = true;
  VehicleServiceFramework runtime(config);
  check(runtime.start_paused(), "static metadata configuration runtime starts paused");
  auto invalid_descriptors = descriptors;
  ++invalid_descriptors[0].first_release_ns;
  check(runtime.configure_release_forecasts(forecasts, invalid_descriptors),
        "invalid descriptors retain usable reference forecasts");
  check(Access::query(runtime, 90).has_value() &&
            runtime.counts().static_metadata_builds == 0 &&
            runtime.counts().static_metadata_fallbacks == 1,
        "public configuration falls back after descriptor mismatch");
  runtime.stop();
}

void incremental_periodic_tests() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 180, 10, 9, {"a", 0, "run"}, 0, 1000},
      {100, 180, 10, 3, {"a", 1, "run"}, 0, 1000},
      {100, 150, 15, 8, {"b", 0, "run"}, 0, 1000},
      {150, 230, 10, 1, {"a", 2, "run"}, 0, 1000},
      {160, 210, 15, 2, {"b", 1, "run"}, 0, 1000}};
  const std::vector<PeriodicForecastDescriptor> descriptors{
      {"a", "run", 100, 50, 80, 2, 3, 10},
      {"b", "run", 100, 60, 50, 1, 2, 15}};
  for (bool use_static : {false, true}) {
    for (bool use_cache : {false, true}) {
      for (bool valid : {false, true}) {
        auto reference_options = options(false, forecasts);
        auto accelerated_options = options(use_cache, forecasts);
        reference_options.pcas->forecast_stale_after_ns = 1000;
        accelerated_options.pcas->forecast_stale_after_ns = 1000;
        reference_options.pcas->release_aware.release_jitter_ns = 1000;
        accelerated_options.pcas->release_aware.release_jitter_ns = 1000;
        accelerated_options.pcas_static_periodic_metadata = use_static;
        accelerated_options.pcas_incremental_periodic_index = true;
        accelerated_options.periodic_forecast_descriptors = descriptors;
        if (!valid) ++accelerated_options.periodic_forecast_descriptors[0].period_ns;
        VehicleServiceFramework reference(reference_options);
        VehicleServiceFramework accelerated(accelerated_options);
        RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 1, 300, 175},
                               1, 0, 40, 100};
        Access::queue(reference, request);
        Access::queue(accelerated, request);
        for (auto now : {60ULL, 70ULL, 80ULL, 90ULL, 99ULL, 100ULL, 101ULL,
                         110ULL, 119ULL, 120ULL, 135ULL, 149ULL, 150ULL,
                         159ULL, 160ULL, 174ULL, 175ULL, 250ULL, 100ULL}) {
          compare_query(reference, accelerated, now);
          check(same_decision(Access::decision(reference, now),
                              Access::decision(accelerated, now)),
                "incremental decision and prediction budget match reference");
          if (now == 101) {
            for (auto id : {3ULL, 8ULL, 3ULL, 999ULL}) {
              Access::observe(reference, id);
              Access::observe(accelerated, id);
            }
          }
        }
        const auto counts = accelerated.counts();
        check(counts.incremental_index_builds == (valid ? 1 : 0) &&
                  (valid ? counts.incremental_index_queries > 0 &&
                               counts.incremental_index_removals >= 2
                         : counts.incremental_index_queries == 0 &&
                               counts.incremental_index_fallbacks > 0) &&
                  counts.incremental_index_regressions > 0,
              "incremental activation, removals and regression fallback are exercised");
        check(counts.forecast_cache_fallbacks == counts.incremental_index_fallbacks &&
                  (valid || counts.forecast_cache_hits == 0),
              "unsupported metadata and regression reach reference index");
      }
    }
  }
}

void incremental_past_mask_test() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 200, 90, 5, {"past", 0, "run"}, 0, 1000},
      {110, 160, 10, 1, {"future", 0, "run"}, 0, 1000}};
  auto config = options(false, forecasts);
  config.pcas->forecast_stale_after_ns = 1000;
  config.pcas_incremental_periodic_index = true;
  config.periodic_forecast_descriptors = {
      {"past", "run", 100, 50, 100, 1, 1, 90},
      {"future", "run", 110, 50, 50, 1, 1, 10}};
  VehicleServiceFramework runtime(config);
  check(!Access::query(runtime, 1), "incremental empty horizon returns no forecast");
  const auto selected = Access::query(runtime, 105);
  check(selected && selected->forecast_index == 5 && selected->release_ns == 100 &&
            runtime.counts().incremental_index_queries > 0,
        "incremental query preserves jitter past-forecast masking");
  Access::observe(runtime, 5);
  const auto next = Access::query(runtime, 105);
  check(next && next->forecast_index == 1 && runtime.counts().incremental_index_removals == 1,
        "incremental removal exposes original future forecast");
  Access::observe(runtime, 1);
  check(!Access::query(runtime, 105) && !Access::query(runtime, 300),
        "incremental EOF does not synthesize further forecasts");
}

void randomized_incremental_tests() {
  std::uint64_t random = 987654321;
  std::uint64_t total_queries = 0;
  std::uint64_t total_removals = 0;
  std::uint64_t total_static_queries = 0;
  std::uint64_t total_exceptions = 0;
  const auto next = [&random]() {
    random = random * 6364136223846793005ULL + 1442695040888963407ULL;
    return random >> 32;
  };
  for (unsigned trial = 0; trial < 100; ++trial) {
    std::vector<ReleaseForecast> forecasts;
    std::vector<PeriodicForecastDescriptor> descriptors;
    for (std::uint64_t task = 0; task < 3; ++task) {
      const auto name = std::to_string(task);
      const auto first = 30 + next() % 20;
      const auto period = 5 + next() % 30;
      const auto count = 3 + next() % 5;
      const auto burst = 1 + next() % count;
      const auto deadline = 20 + next() % 50;
      const auto cost = 1 + next() % 10;
      descriptors.push_back({name, "run", first, period, deadline, burst, count, cost});
      for (std::uint64_t sequence = 0; sequence < count; ++sequence) {
        const auto release = first + sequence / burst * period;
        forecasts.push_back({release, release + deadline, cost,
                             1000 + task * 100 + sequence,
                             {name, sequence, "run"}, 0, 1000});
      }
    }
    forecasts.push_back({80, 1080, 1, 99998, {"mutable", 0, "run"}, 0, 1000});
    descriptors.push_back({"mutable", "run", 80, 1000, 1000, 1, 1, 1});
    forecasts.push_back({70, 1070, 1, 99999, {"anchor", 0, "run"}, 0, 1000});
    descriptors.push_back({"anchor", "run", 70, 1000, 1000, 1, 1, 1});
    auto reference_config = options(false, forecasts);
    auto config = options(trial % 2 == 0, forecasts);
    reference_config.pcas->forecast_stale_after_ns = 10000;
    config.pcas->forecast_stale_after_ns = 10000;
    reference_config.pcas->release_aware = {100, 10000, 2, 10000};
    config.pcas->release_aware = reference_config.pcas->release_aware;
    reference_config.pcas->work_diagnostics = true;
    config.pcas->work_diagnostics = true;
    config.pcas_static_periodic_metadata = trial % 3 == 0;
    config.pcas_incremental_periodic_index = true;
    config.periodic_forecast_descriptors = descriptors;
    auto static_only_config = reference_config;
    static_only_config.pcas_static_periodic_metadata = true;
    static_only_config.periodic_forecast_descriptors = descriptors;
    VehicleServiceFramework reference(reference_config);
    VehicleServiceFramework accelerated(config);
    VehicleServiceFramework static_only(static_only_config);
    const RuntimeRequest probe{JobRelease{JobId{"probe", 0, "run"}, 1, 2000, std::nullopt},
                               1, 0, 10, 999};
    Access::queue(reference, probe);
    Access::queue(accelerated, probe);
    Access::queue(static_only, probe);
    std::uint64_t now = 45;
    compare_query(reference, accelerated, now);
    compare_query(reference, static_only, now);
    const auto before_mutation = accelerated.counts();
    const auto static_before_mutation = static_only.counts();
    Access::observe(reference, 99998);
    Access::observe(accelerated, 99998);
    Access::observe(static_only, 99998);
    compare_query(reference, accelerated, now);
    compare_query(reference, accelerated, now);
    compare_query(reference, static_only, now);
    const auto after_mutation = accelerated.counts();
    check(after_mutation.incremental_index_removals == before_mutation.incremental_index_removals + 1 &&
              after_mutation.incremental_index_queries > before_mutation.incremental_index_queries &&
              (!config.pcas_forecast_query_cache ||
               after_mutation.forecast_cache_hits > before_mutation.forecast_cache_hits),
          "random periodic index performs a real removal and post-mutation accelerated query");
    check(static_only.counts().static_metadata_queries > static_before_mutation.static_metadata_queries,
          "random static-only path performs a post-mutation metadata lookup");
    for (unsigned step = 0; step < 150; ++step) {
      if (next() % 5 == 0) {
        const auto id = forecasts[next() % (forecasts.size() - 2)].forecast_index;
        Access::observe(reference, id);
        Access::observe(accelerated, id);
        Access::observe(static_only, id);
      } else {
        now = next() % 8 == 0 ? next() % 160 :
            std::min<std::uint64_t>(200, now + next() % 5);
        compare_query(reference, accelerated, now);
        compare_query(reference, static_only, now);
        const auto left = Access::decision(reference, now);
        const auto right = Access::decision(accelerated, now);
        const auto static_decision = Access::decision(static_only, now);
        check(same_decision(left, right) && same_work(left.pcas_work, right.pcas_work),
              "trusted randomized periodic decisions match reference after mutations");
        check(same_decision(left, static_decision) &&
                  same_work(left.pcas_work, static_decision.pcas_work),
              "trusted randomized static-only decisions match reference after mutations");
      }
    }
    check(accelerated.counts().incremental_index_builds == 1 &&
              accelerated.counts().incremental_index_queries > 1 &&
              accelerated.counts().incremental_index_removals > 0 &&
              accelerated.counts().acceleration_exception_transitions == 0 &&
              (!config.pcas_forecast_query_cache || accelerated.counts().forecast_cache_hits > 0),
          "trusted randomized stream stays accelerated with queries and removals");
    check(static_only.counts().acceleration_exception_transitions == 0 &&
              static_only.counts().static_metadata_queries >= 10,
          "trusted randomized static-only path remains active");
    total_queries += accelerated.counts().incremental_index_queries;
    total_removals += accelerated.counts().incremental_index_removals;
    total_static_queries += static_only.counts().static_metadata_queries;
    total_exceptions += accelerated.counts().acceleration_exception_transitions +
                        static_only.counts().acceleration_exception_transitions;
  }
  std::cout << "trusted_periodic_trials=100 incremental_queries=" << total_queries
            << " removals=" << total_removals << " static_queries=" << total_static_queries
            << " exception_transitions=" << total_exceptions << '\n';
}

struct ExceptionRun {
  DispatchResult admission;
  std::optional<ReleaseForecast> selected;
  DispatchDecision decision;
  RuntimeCounts before_query;
  RuntimeCounts after_query;
  bool completed;
};

ExceptionRun run_observed_exception(unsigned flags, unsigned scenario) {
  const auto release = scenario == 1 ? 90ULL : 95ULL;
  const std::vector<ReleaseForecast> forecasts{
      {release, 200, 5, 0, {"ready", 0, "run"}, 80, 1000},
      {120, 160, 10, 1, {"future", 0, "run"}, 80, 1000}};
  const std::vector<PeriodicForecastDescriptor> descriptors{
      {"ready", "run", release, 100, 200 - release, 1, 1, 5},
      {"future", "run", 120, 100, 40, 1, 1, 10}};
  std::atomic<std::uint64_t> clock{100};
  auto config = options((flags & 1U) != 0, {});
  config.pcas_static_periodic_metadata = (flags & 2U) != 0;
  config.pcas_incremental_periodic_index = (flags & 4U) != 0;
  config.pcas->release_aware.release_jitter_ns = 5;
  config.pcas->forecast_stale_after_ns = 1000;
  config.pcas->work_diagnostics = true;
  config.monotonic_clock = [&clock] { return clock.load(); };
  VehicleServiceFramework runtime(config);
  const bool ready = runtime.register_service("service", [&](const RuntimeRequest&) {
    if (scenario == 2) clock.store(106);
    if (scenario == 4) clock.store(105);
  }) && runtime.start_paused() &&
      runtime.configure_release_forecasts(forecasts, descriptors);
  if (!ready) return {DispatchResult::NotRunning, {}, {}, {}, {}, false};
  const auto warm_time = scenario == 1 ? 95 : 100;
  static_cast<void>(Access::query(runtime, warm_time));
  static_cast<void>(Access::query(runtime, warm_time));
  if (!runtime.release_workers()) return {DispatchResult::NotRunning, {}, {}, {}, {}, false};
  RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, release, 200, std::nullopt},
                         100, 0, 5, 0};
  if (scenario == 3) request.release.deadline_ns = 201;
  if (scenario == 5) request.actual_release_ns = release - 1;
  std::vector<BatchDispatchItem> batch{{"service", request}};
  if (scenario == 6) {
    batch.push_back({"service", RuntimeRequest{
        JobRelease{JobId{"future", 0, "run"}, 120, 160, std::nullopt}, 120, 0, 10, 1}});
  }
  const auto admission = scenario == 7
      ? std::vector<DispatchResult>{runtime.dispatch("service", request)}
      : runtime.dispatch_same_release_batch(std::move(batch));
  const bool completed = runtime.wait_idle(std::chrono::seconds{2});
  runtime.stop();
  if (scenario == 0) clock.store(106);
  const bool restarted = runtime.start_paused();
  const auto before = runtime.counts();
  const auto selected = Access::query(runtime, clock.load());
  const auto after = runtime.counts();
  runtime.stop();
  Access::queue(runtime, RuntimeRequest{JobRelease{JobId{"probe", 0, "run"}, 1, 300, std::nullopt},
                                       1, 0, 10, 999});
  const auto decision = Access::decision(runtime, clock.load());
  return {admission.empty() ? DispatchResult::NotRunning : admission.front(),
          selected, decision, before, after, completed && restarted};
}

void observed_exception_tests() {
  for (unsigned scenario = 0; scenario <= 7; ++scenario) {
    const auto reference = run_observed_exception(0, scenario);
    const auto expected = scenario == 3 || scenario == 5 || scenario == 6 || scenario == 7
        ? DispatchResult::InvalidRequest : DispatchResult::Accepted;
    check(reference.completed && reference.admission == expected,
          "reference admission completes with expected outcome");
    for (unsigned flags = 1; flags < 8; ++flags) {
      const auto actual = run_observed_exception(flags, scenario);
      check(actual.completed && actual.admission == reference.admission &&
                same_forecast(actual.selected, reference.selected) &&
                same_decision(actual.decision, reference.decision) &&
                actual.decision.pcas_work.recorded &&
                same_work(actual.decision.pcas_work, reference.decision.pcas_work),
            "observed exception preserves reference forecast and full decision");
      const bool exception = scenario == 1 || scenario == 2 || scenario == 3 || scenario == 5 || scenario == 6 || scenario == 7;
      check(actual.after_query.acceleration_exception_transitions == (exception ? 1 : 0) &&
                actual.after_query.acceleration_exception_jitter == (scenario == 1 ? 1 : 0) &&
                actual.after_query.acceleration_exception_overrun == (scenario == 2 ? 1 : 0) &&
                actual.after_query.acceleration_exception_mismatch == (scenario == 3 || scenario == 5 || scenario == 6 || scenario == 7 ? 1 : 0) &&
                actual.before_query.released == reference.before_query.released &&
                actual.before_query.deadline_miss_count == reference.before_query.deadline_miss_count,
            "jitter, overrun, mismatch and exact boundaries are classified");
      if (exception) {
        check(actual.after_query.acceleration_exception_reference_queries ==
                  actual.before_query.acceleration_exception_reference_queries + 1 &&
                  actual.after_query.forecast_cache_hits == actual.before_query.forecast_cache_hits &&
                  actual.after_query.static_metadata_queries == actual.before_query.static_metadata_queries &&
                  actual.after_query.incremental_index_queries == actual.before_query.incremental_index_queries,
              "post-exception query uses reference instead of accelerated representations");
      }
    }
  }
}

void forecast_metadata_exception_tests() {
  for (unsigned flags = 1; flags < 8; ++flags) {
    for (unsigned scenario = 0; scenario < 6; ++scenario) {
      std::vector<ReleaseForecast> forecasts{
          {120, 160, 10, 7, {"future", 0, "run"}, 80, 1000}};
      if (scenario == 0) forecasts[0].observed_at_ns = std::nullopt;
      if (scenario == 1) forecasts[0].confidence_milli = std::nullopt;
      if (scenario == 2) forecasts[0].confidence_milli = 999;
      if (scenario == 3) forecasts[0].confidence_milli = 1001;
      if (scenario == 4) forecasts[0].observed_at_ns = 101;
      if (scenario == 5) forecasts[0].observed_at_ns = 59;
      auto reference_config = options(false, forecasts);
      auto config = options((flags & 1U) != 0, forecasts);
      reference_config.pcas->work_diagnostics = true;
      config.pcas->work_diagnostics = true;
      config.pcas_static_periodic_metadata = (flags & 2U) != 0;
      config.pcas_incremental_periodic_index = (flags & 4U) != 0;
      config.periodic_forecast_descriptors = {{"future", "run", 120, 100, 40, 1, 1, 10}};
      VehicleServiceFramework reference(reference_config);
      VehicleServiceFramework actual(config);
      compare_query(reference, actual, 100);
      RuntimeRequest request{JobRelease{JobId{"probe", 0, "run"}, 90, 200, std::nullopt},
                             90, 0, 20, 99};
      Access::queue(reference, request);
      Access::queue(actual, request);
      const auto reference_decision = Access::decision(reference, 100);
      const auto actual_decision = Access::decision(actual, 100);
      check(actual_decision.pcas_work.recorded && same_decision(reference_decision, actual_decision) &&
                same_work(reference_decision.pcas_work, actual_decision.pcas_work),
            "uncertain metadata preserves full reference decision");
      const auto counts = actual.counts();
      check(counts.acceleration_exception_transitions == 1 &&
                counts.acceleration_exception_metadata == 1 &&
                counts.acceleration_exception_reference_queries >= 2 &&
                counts.forecast_cache_hits == 0 && counts.static_metadata_queries == 0 &&
                counts.incremental_index_queries == 0,
            "uncertain metadata disables all enabled accelerated representations");
    }
  }
  std::vector<ReleaseForecast> boundary{{120, 160, 10, 7, {"future", 0, "run"}, 60, 1000}};
  auto config = options(true, boundary);
  config.pcas_static_periodic_metadata = true;
  config.pcas_incremental_periodic_index = true;
  config.periodic_forecast_descriptors = {{"future", "run", 120, 100, 40, 1, 1, 10}};
  VehicleServiceFramework runtime(config);
  static_cast<void>(Access::query(runtime, 100));
  check(runtime.counts().acceleration_exception_transitions == 0,
        "forecast age equal to stale threshold remains valid");
  static_cast<void>(Access::query(runtime, 101));
  check(runtime.counts().acceleration_exception_metadata == 1 &&
            runtime.counts().acceleration_exception_reference_queries == 1,
        "forecast age above stale threshold forces reference lookup");
  std::vector<ReleaseForecast> distant{
      {120, 160, 10, 7, {"near", 0, "run"}, 80, 1000},
      {1000, 1040, 10, 8, {"far", 0, "run"}, std::nullopt, 1000}};
  auto distant_config = options(true, distant);
  distant_config.pcas_static_periodic_metadata = true;
  distant_config.pcas_incremental_periodic_index = true;
  distant_config.periodic_forecast_descriptors = {
      {"near", "run", 120, 100, 40, 1, 1, 10},
      {"far", "run", 1000, 100, 40, 1, 1, 10}};
  VehicleServiceFramework reference(options(false, distant));
  VehicleServiceFramework conservative(distant_config);
  compare_query(reference, conservative, 100);
  check(conservative.counts().acceleration_exception_metadata == 1 &&
            conservative.counts().acceleration_exception_reference_queries == 1,
        "uncertain out-of-horizon metadata conservatively uses reference");
}

void unobserved_release_exception_tests() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 105, 5, 7, {"future", 0, "run"}, 80, 1000}};
  for (unsigned flags = 1; flags < 8; ++flags) {
    auto reference_config = options(false, forecasts);
    auto config = options((flags & 1U) != 0, forecasts);
    reference_config.pcas->work_diagnostics = true;
    config.pcas->work_diagnostics = true;
    reference_config.pcas->release_aware = {30, 5, 0, 200};
    config.pcas->release_aware = reference_config.pcas->release_aware;
    config.pcas_static_periodic_metadata = (flags & 2U) != 0;
    config.pcas_incremental_periodic_index = (flags & 4U) != 0;
    config.periodic_forecast_descriptors = {{"future", "run", 100, 100, 5, 1, 1, 5}};
    VehicleServiceFramework reference(reference_config);
    VehicleServiceFramework actual(config);
    compare_query(reference, actual, 100);
    check(actual.counts().acceleration_exception_transitions == 0,
          "reference pruning does not report arrival or immediate exception");
    compare_query(reference, actual, 105);
    check(actual.counts().acceleration_exception_unobserved == 0,
          "unobserved release at the jitter boundary is not beyond jitter");
    compare_query(reference, actual, 106);
    RuntimeRequest request{JobRelease{JobId{"probe", 0, "run"}, 90, 200, std::nullopt},
                           90, 0, 20, 99};
    Access::queue(reference, request);
    Access::queue(actual, request);
    const auto reference_decision = Access::decision(reference, 106);
    const auto actual_decision = Access::decision(actual, 106);
    check(actual_decision.pcas_work.recorded && same_decision(reference_decision, actual_decision) &&
              same_work(reference_decision.pcas_work, actual_decision.pcas_work),
          "unobserved release fallback preserves full reference decision");
    const auto counts = actual.counts();
    check(counts.acceleration_exception_unobserved == 1 &&
              counts.acceleration_exception_transitions == 1 &&
              counts.acceleration_exception_reference_queries >= 2,
          "unobserved release remains detectable after reference pruning");
  }
}

void single_submission_lifecycle_test() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 200, 10, 0, {"ready", 0, "run"}, 0, 1000}};
  auto config = options(true, forecasts);
  config.pcas_static_periodic_metadata = true;
  config.pcas_incremental_periodic_index = true;
  config.periodic_forecast_descriptors = {{"ready", "run", 100, 100, 100, 1, 1, 10}};
  config.pcas->forecast_stale_after_ns = 1000;
  config.monotonic_clock = [] { return 100; };
  VehicleServiceFramework runtime(config);
  const RuntimeRequest request{JobRelease{JobId{"ready", 0, "run"}, 100, 200, std::nullopt},
                               100, 0, 10, 0};
  check(runtime.dispatch("service", request) == DispatchResult::InvalidRequest &&
            runtime.counts().acceleration_exception_mismatch == 0,
        "single PCAS request before start remains invalid without latching");
  check(runtime.register_service("service", [](const RuntimeRequest&) {}) && runtime.start_paused(),
        "single-request lifecycle starts paused");
  static_cast<void>(Access::query(runtime, 100));
  check(runtime.dispatch("service", request) == DispatchResult::InvalidRequest &&
            runtime.counts().acceleration_exception_mismatch == 0,
        "single PCAS request while paused remains invalid without latching");
  check(runtime.release_workers(), "single-request lifecycle releases worker");
  const auto legacy_before = runtime.counts();
  check(runtime.dispatch("service", request) == DispatchResult::InvalidRequest &&
            runtime.counts().acceleration_exception_mismatch == 1 &&
            runtime.counts().acceleration_exception_transitions == 1 &&
            same_legacy_counts(legacy_before, runtime.counts()) &&
            runtime.counts().released == 0 && runtime.queue_depth() == 0 &&
            runtime.terminal_outcomes().empty(),
        "active single PCAS rejection latches without changing accounting");
  runtime.stop();
  check(runtime.dispatch("service", request) == DispatchResult::InvalidRequest &&
            runtime.counts().acceleration_exception_mismatch == 1 && runtime.start_paused(),
        "stopped rejection does not relatch and restart remains supported");
  const auto before = runtime.counts();
  const auto forecast = Access::query(runtime, 100);
  const auto after = runtime.counts();
  check(forecast && forecast->forecast_index == 0 &&
            after.acceleration_exception_reference_queries == before.acceleration_exception_reference_queries + 1,
        "single-request exception survives restart and queries reference index");
  runtime.stop();
  Access::reset(runtime, forecasts);
  const auto reset_before = runtime.counts();
  static_cast<void>(Access::query(runtime, 100));
  const auto reset_after = runtime.counts();
  check(reset_after.acceleration_exception_transitions == 1 &&
            reset_after.acceleration_exception_reference_queries == reset_before.acceleration_exception_reference_queries &&
            reset_after.incremental_index_queries > reset_before.incremental_index_queries,
        "forecast-index reinitialization clears the latch and permits acceleration");
}

void rejected_observation_boundary_test() {
  const std::vector<ReleaseForecast> forecasts{
      {100, 200, 10, 0, {"ready", 0, "run"}, 0, 1000},
      {100, 210, 10, 1, {"ready", 1, "run"}, 0, 1000},
      {120, 220, 5, 2, {"future", 0, "run"}, 0, 1000}};
  const std::vector<PeriodicForecastDescriptor> descriptors{
      {"ready", "run", 100, 100, 100, 1, 1, 10},
      {"ready-two", "run", 100, 100, 110, 1, 1, 10},
      {"future", "run", 120, 100, 100, 1, 1, 5}};
  auto configured_forecasts = forecasts;
  configured_forecasts[1].id.task_id = "ready-two";
  configured_forecasts[1].id.sequence = 0;
  std::atomic<std::uint64_t> clock{100};
  auto config = options(true, {});
  config.pcas->release_aware.release_jitter_ns = 10;
  config.pcas->forecast_stale_after_ns = 1000;
  config.pcas_static_periodic_metadata = true;
  config.pcas_incremental_periodic_index = true;
  config.monotonic_clock = [&clock] { return clock.load(); };
  VehicleServiceFramework runtime(config);
  auto reference_config = config;
  reference_config.pcas_forecast_query_cache = false;
  reference_config.pcas_static_periodic_metadata = false;
  reference_config.pcas_incremental_periodic_index = false;
  reference_config.release_forecasts = configured_forecasts;
  VehicleServiceFramework reference(reference_config);
  check(runtime.register_service("service", [](const RuntimeRequest&) {}) && runtime.start_paused() &&
            runtime.configure_release_forecasts(configured_forecasts, descriptors),
        "rejected-observation fixture configures authoritative descriptors");
  Access::set_seen_capacity(runtime, 1);
  check(runtime.release_workers(), "rejected-observation fixture releases worker");
  RuntimeRequest first{JobRelease{JobId{"ready", 0, "run"}, 100, 200, std::nullopt},
                       100, 0, 10, 0};
  RuntimeRequest second{JobRelease{JobId{"ready-two", 0, "run"}, 100, 210, std::nullopt},
                        100, 0, 10, 1};
  const auto before_unknown = runtime.counts();
  const auto unknown = runtime.dispatch_same_release_batch({{"unknown", first}});
  check(unknown == std::vector<DispatchResult>{DispatchResult::UnknownService} &&
            Access::observed(runtime, 0) && runtime.counts().released == 0 &&
            Access::active(runtime, 0) &&
            same_legacy_counts(before_unknown, runtime.counts()) &&
            runtime.terminal_outcomes().empty(),
        "valid matching unknown-service submission is observed but not admitted");
  const auto still_indexed = Access::query(runtime, 100);
  check(still_indexed && still_indexed->forecast_index == 0 &&
            same_forecast(still_indexed, Access::query(reference, 100)),
        "unknown-service observation does not consume the reference forecast");
  const auto accepted = runtime.dispatch_same_release_batch({{"service", first}});
  check(accepted == std::vector<DispatchResult>{DispatchResult::Accepted} &&
            runtime.wait_idle(std::chrono::seconds{2}),
        "known-service submission is admitted and completes");
  runtime.stop();
  Access::reset(runtime, configured_forecasts);
  Access::reset(reference, configured_forecasts);
  check(!Access::observed(runtime, 0) && runtime.start_paused() && runtime.release_workers(),
        "reinitialized index clears observation while preserving duplicate ledger");
  const auto before_duplicate = runtime.counts();
  const auto duplicate = runtime.dispatch_same_release_batch({{"service", first}});
  check(duplicate == std::vector<DispatchResult>{DispatchResult::DuplicateJob} &&
            Access::observed(runtime, 0) && Access::active(runtime, 0) && runtime.counts().released == 1 &&
            same_legacy_counts(before_duplicate, runtime.counts()) &&
            runtime.terminal_outcomes().size() == 1,
        "valid matching duplicate remains observed without new terminal accounting");
  auto expected_capacity_counts = runtime.counts();
  ++expected_capacity_counts.capacity_reached;
  const auto capacity = runtime.dispatch_same_release_batch({{"service", second}});
  check(capacity == std::vector<DispatchResult>{DispatchResult::CapacityReached} &&
            Access::observed(runtime, 1) && Access::active(runtime, 1) && runtime.counts().capacity_reached == 1 &&
            same_legacy_counts(expected_capacity_counts, runtime.counts()) &&
            runtime.counts().released == 1 && runtime.terminal_outcomes().size() == 1,
        "valid matching capacity rejection is observed but not admitted");
  const auto capacity_indexed = Access::query(runtime, 100);
  check(capacity_indexed && capacity_indexed->forecast_index == 0 &&
            same_forecast(capacity_indexed, Access::query(reference, 100)),
        "duplicate and capacity rejections preserve reference forecast selection");
  runtime.stop();
  clock.store(111);
  check(runtime.start_paused() && Access::observed(runtime, 0) && Access::observed(runtime, 1),
        "matching-submission observation bits persist across stop and restart");
  compare_query(reference, runtime, 111);
  check(runtime.counts().acceleration_exception_unobserved == 0 &&
            runtime.counts().acceleration_exception_transitions == 0,
        "observed rejected submissions do not become overdue after restart");
  runtime.stop();
  Access::reset(runtime, configured_forecasts);
  Access::reset(reference, configured_forecasts);
  check(!Access::observed(runtime, 0) && !Access::observed(runtime, 1),
        "forecast-index reinitialization clears matching-submission observations");
  compare_query(reference, runtime, 111);
  check(runtime.counts().acceleration_exception_unobserved == 1 &&
            runtime.counts().acceleration_exception_transitions == 1 &&
            runtime.counts().acceleration_exception_reference_queries > 0,
        "new configuration detects overdue release and uses reference index");
  const RuntimeRequest probe{JobRelease{JobId{"probe", 0, "run"}, 1, 300, std::nullopt},
                             1, 0, 10, 999};
  Access::queue(reference, probe);
  Access::queue(runtime, probe);
  check(same_decision(Access::decision(reference, 111), Access::decision(runtime, 111)),
        "reset observation fallback retains the exact reference decision");
}

struct PublicResult {
  std::vector<DispatchResult> admission;
  RuntimeCounts counts;
  std::vector<DispatchTelemetryEvent> decisions;
  std::vector<zonalsdv::common::TerminalOutcome> terminals;
  bool completed;
};

PublicResult run_periodic_public(bool cache, bool static_enabled, bool incremental) {
  std::vector<ReleaseForecast> forecasts;
  std::vector<PeriodicForecastDescriptor> descriptors;
  for (std::uint64_t index = 0; index < 4; ++index) {
    const auto name = "ready" + std::to_string(index);
    forecasts.push_back({90, 200 + index, 5, index, {name, 0, "run"}, 80, 1000});
    descriptors.push_back({name, "run", 90, 100, 110 + index, 1, 1, 5});
  }
  forecasts.push_back({120, 140, 10, 4, {"future", 0, "run"}, 80, 1000});
  descriptors.push_back({"future", "run", 120, 100, 20, 1, 1, 10});
  auto config = options(cache, {});
  config.pcas->work_diagnostics = true;
  config.pcas_static_periodic_metadata = static_enabled;
  config.pcas_incremental_periodic_index = incremental;
  config.queue_capacity = 2;
  config.tracing_enabled = true;
  config.monotonic_clock = [] { return 100; };
  VehicleServiceFramework runtime(config);
  if (!runtime.register_service("service", [](const RuntimeRequest&) {}) ||
      !runtime.start_paused() ||
      !runtime.configure_release_forecasts(forecasts, descriptors) ||
      !runtime.release_workers()) return {{}, {}, {}, {}, false};
  std::vector<BatchDispatchItem> batch;
  for (std::uint64_t index = 0; index < 4; ++index) {
    const auto ttl = index == 0 ? std::optional<std::uint64_t>{95} : std::nullopt;
    batch.push_back({"service", {JobRelease{{"ready" + std::to_string(index), 0, "run"},
                                            90, 200 + index, ttl}, 100, 0, 5, index}});
  }
  auto admission = runtime.dispatch_same_release_batch(std::move(batch));
  const auto completed = runtime.wait_idle(std::chrono::seconds{2});
  runtime.stop();
  std::vector<DispatchTelemetryEvent> decisions;
  for (const auto& event : runtime.dispatch_telemetry_snapshot()) {
    if (event.outcome != DispatchTelemetryOutcome::NoReadyIdle) decisions.push_back(event);
  }
  return {std::move(admission), runtime.counts(), std::move(decisions),
          runtime.terminal_outcomes(), completed};
}

void periodic_public_admission_tests() {
  const auto reference = run_periodic_public(false, false, false);
  const std::vector<DispatchResult> expected{DispatchResult::Expired,
      DispatchResult::Accepted, DispatchResult::Accepted, DispatchResult::QueueFull};
  check(reference.completed && reference.admission == expected &&
            reference.terminals.size() == 4 && reference.decisions.size() == 2,
        "controlled admission reference conserves all four jobs");
  for (bool cache : {false, true}) {
    for (bool static_enabled : {false, true}) {
      for (bool incremental : {false, true}) {
        const auto result = run_periodic_public(cache, static_enabled, incremental);
        check(result.completed && result.admission == reference.admission &&
                  result.terminals.size() == reference.terminals.size() &&
                  result.decisions.size() == reference.decisions.size() &&
                  result.counts.static_metadata_builds == (static_enabled ? 1 : 0) &&
                  result.counts.incremental_index_builds == (incremental ? 1 : 0),
              "eight-mode admission and metadata activation match reference");
        if (result.terminals.size() == reference.terminals.size()) {
          for (std::size_t index = 0; index < result.terminals.size(); ++index) {
            const auto& left = reference.terminals[index];
            const auto& right = result.terminals[index];
            check(left.id.task_id == right.id.task_id && left.id.run_id == right.id.run_id &&
                      left.id.sequence == right.id.sequence && left.status == right.status &&
                      left.reason == right.reason && left.terminal_ns == right.terminal_ns &&
                      left.work_completion_ns == right.work_completion_ns &&
                      left.result_delivery_ns == right.result_delivery_ns,
                  "eight-mode terminal identity and outcome match reference");
          }
        }
        if (result.decisions.size() == reference.decisions.size()) {
          for (std::size_t index = 0; index < result.decisions.size(); ++index) {
            const auto& left = reference.decisions[index];
            const auto& right = result.decisions[index];
            check(left.pcas_work.recorded && right.pcas_work.recorded &&
                      right.pcas_work.forecast_visits == 1 &&
                      right.pcas_work.forecast_charged == 1 &&
                      right.pcas_work.baseline_entries == 0,
                  "eight-mode runtime retains exact PCAS work diagnostics");
            check(left.outcome == right.outcome && left.selected_id && right.selected_id &&
                      left.selected_id->task_id == right.selected_id->task_id &&
                      left.selected_id->run_id == right.selected_id->run_id &&
                      left.selected_id->sequence == right.selected_id->sequence &&
                      left.selected_enqueue_order == right.selected_enqueue_order &&
                      left.pcas_action == right.pcas_action &&
                      left.pcas_fallback_reason == right.pcas_fallback_reason &&
                      left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
                      left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
                      left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
                      left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
                      left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
                      left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
                      left.pcas_prediction_steps == right.pcas_prediction_steps &&
                      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget,
                  "eight-mode selected decision fields match reference");
          }
        }
      }
    }
  }
}

PublicResult run_public(bool enabled) {
  std::vector<ReleaseForecast> forecasts{
      {90, 200, 5, 0, {"ready", 0, "run"}, 80, 1000},
      {90, 201, 5, 1, {"ready", 1, "run"}, 80, 1000},
      {90, 202, 5, 2, {"ready", 2, "run"}, 80, 1000},
      {90, 203, 5, 3, {"ready", 3, "run"}, 80, 1000},
      {120, 140, 10, 4, {"future", 0, "run"}, 80, 1000}};
  auto config = options(enabled, {});
  config.queue_capacity = 2;
  config.tracing_enabled = true;
  config.monotonic_clock = [] { return 100; };
  VehicleServiceFramework runtime(config);
  const auto ready = runtime.register_service("service", [](const RuntimeRequest&) {}) &&
      runtime.start_paused() && runtime.configure_release_forecasts(forecasts) &&
      runtime.release_workers();
  if (!ready) return {{}, {}, {}, {}, false};
  std::vector<BatchDispatchItem> batch;
  for (std::uint64_t index = 0; index < 4; ++index) {
    const auto ttl = index == 0 ? std::optional<std::uint64_t>{95} : std::nullopt;
    batch.push_back({"service", {JobRelease{{"ready", index, "run"}, 90,
                                            200 + index, ttl}, 100, 0, 5, index}});
  }
  auto admission = runtime.dispatch_same_release_batch(std::move(batch));
  const auto completed = runtime.wait_idle(std::chrono::seconds{2});
  runtime.stop();
  std::vector<DispatchTelemetryEvent> decisions;
  for (const auto& event : runtime.dispatch_telemetry_snapshot()) {
    if (event.outcome != DispatchTelemetryOutcome::NoReadyIdle) {
      decisions.push_back(event);
    }
  }
  return {std::move(admission), runtime.counts(), std::move(decisions),
          runtime.terminal_outcomes(), completed};
}

void public_runtime_test() {
  const auto reference = run_public(false);
  const auto cached = run_public(true);
  const std::vector<DispatchResult> expected{DispatchResult::Expired,
      DispatchResult::Accepted, DispatchResult::Accepted, DispatchResult::QueueFull};
  check(reference.completed && cached.completed && reference.admission == expected &&
            cached.admission == expected, "public admission, TTL and queue full");
  check(reference.counts.expired_before_work == cached.counts.expired_before_work &&
            reference.counts.queue_full == cached.counts.queue_full &&
            reference.counts.completed_on_time == cached.counts.completed_on_time,
        "public terminal counts differ");
  check(reference.terminals.size() == cached.terminals.size(), "terminal size differs");
  check(reference.terminals.size() == 4, "controlled-clock terminal count conserves all requests");
  bool seen[4]{};
  for (const auto& terminal : reference.terminals) {
    if (terminal.id.run_id != "run" || terminal.id.task_id != "ready" ||
        terminal.id.sequence >= 4 || seen[terminal.id.sequence]) {
      check(false, "controlled-clock terminal identity is invalid or duplicated");
      continue;
    }
    seen[terminal.id.sequence] = true;
    const auto expected_status = terminal.id.sequence == 0
        ? zonalsdv::common::TerminalStatus::Expired
        : terminal.id.sequence == 3 ? zonalsdv::common::TerminalStatus::Dropped
                                    : zonalsdv::common::TerminalStatus::CompletedOnTime;
    check(terminal.status == expected_status, "controlled-clock terminal status differs");
  }
  check(seen[0] && seen[1] && seen[2] && seen[3],
        "controlled-clock terminal identities conserve all requests");
  if (reference.terminals.size() == cached.terminals.size()) {
    for (std::size_t index = 0; index < reference.terminals.size(); ++index) {
      const auto& left = reference.terminals[index];
      const auto& right = cached.terminals[index];
      check(left.id.task_id == right.id.task_id && left.id.sequence == right.id.sequence &&
                left.id.run_id == right.id.run_id && left.status == right.status &&
                left.reason == right.reason && left.terminal_ns == right.terminal_ns &&
                left.work_completion_ns == right.work_completion_ns &&
                left.result_delivery_ns == right.result_delivery_ns,
            "terminal identity or outcome differs");
    }
  }
  check(reference.decisions.size() == cached.decisions.size(),
         "public telemetry event count differs");
  check(reference.decisions.size() == 2 && cached.decisions.size() == 2,
        "both public runtimes record both selected decisions");
  if (reference.decisions.size() != cached.decisions.size()) return;
  for (std::size_t index = 0; index < reference.decisions.size(); ++index) {
    const auto& left = reference.decisions[index];
    const auto& right = cached.decisions[index];
    check(left.outcome == DispatchTelemetryOutcome::Selected && left.selected_id &&
              left.selected_id->run_id == "run" && left.selected_id->task_id == "ready" &&
              left.selected_id->sequence == index + 1,
          "public runtime records the expected selected identity");
    check(right.outcome == DispatchTelemetryOutcome::Selected && right.selected_id &&
              right.selected_id->run_id == "run" && right.selected_id->task_id == "ready" &&
              right.selected_id->sequence == index + 1,
          "cached public runtime records the expected selected identity");
    const bool same_id = left.selected_id.has_value() == right.selected_id.has_value() &&
        (!left.selected_id ||
         (left.selected_id->task_id == right.selected_id->task_id &&
          left.selected_id->run_id == right.selected_id->run_id &&
          left.selected_id->sequence == right.selected_id->sequence));
    check(same_id && left.outcome == right.outcome &&
              left.worker_index == right.worker_index &&
              left.selected_enqueue_order == right.selected_enqueue_order &&
              left.decision_started_ns == right.decision_started_ns &&
              left.decision_completed_ns == right.decision_completed_ns &&
              left.actual_resume_ns == right.actual_resume_ns &&
              left.idle_started_ns == right.idle_started_ns &&
              left.wake_reason == right.wake_reason &&
              left.pcas_action == right.pcas_action &&
              left.pcas_fallback_reason == right.pcas_fallback_reason &&
              left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
              left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
              left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
              left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
              left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
              left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
              left.requested_wake_ns == right.requested_wake_ns &&
              left.pcas_prediction_steps == right.pcas_prediction_steps &&
              left.pcas_prediction_step_budget == right.pcas_prediction_step_budget,
          "public dispatch telemetry differs");
  }
}
}

int main() {
  legacy_counts_aggregate_test();
  work_diagnostic_tests();
  optional_setup_tests();
  deterministic_wait_test();
  boundary_and_mutation_tests();
  decision_tests();
  randomized_tests();
  uncertainty_and_budget_tests();
  saturation_tests();
  periodic_saturation_tests();
  static_periodic_tests();
  incremental_periodic_tests();
  incremental_past_mask_test();
  randomized_incremental_tests();
  observed_exception_tests();
  forecast_metadata_exception_tests();
  unobserved_release_exception_tests();
  single_submission_lifecycle_test();
  rejected_observation_boundary_test();
  public_runtime_test();
  periodic_public_admission_tests();
  if (failures == 0) std::cout << "forecast cache differential tests passed\n";
  return failures == 0 ? 0 : 1;
}
