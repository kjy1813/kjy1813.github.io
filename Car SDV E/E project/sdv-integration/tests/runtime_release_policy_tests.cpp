#include "sdv/runtime.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <vector>

namespace {

using zonalsdv::sdv::DispatchCandidate;
using zonalsdv::sdv::ReleaseAwareOptions;
using zonalsdv::sdv::ReleaseForecast;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::select_release_aware;
using zonalsdv::common::JobId;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

ReleaseAwareOptions policy_options() {
  return ReleaseAwareOptions{1'000, 20, 10, 500};
}

std::vector<DispatchCandidate> ready_jobs() {
  return {{0, 8'000, 619, 0, 0, 0}, {0, 5'000, 1'446, 1, 0, 1}};
}

void test_positive_release_aware_decisions() {
  const std::vector<ReleaseForecast> future{{100, 2'100, 828, 2}};

  const auto limited_idle = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 0, ready_jobs(), future,
      policy_options());
  check(!limited_idle.selected_index.has_value() &&
            limited_idle.wake_ns == std::optional<std::uint64_t>{120},
        "release-aware EDF waits only through the forecast jitter bound");

  const auto cost_slack = select_release_aware(
      SchedulingPolicy::ReleaseAwareCostSlack, 0, ready_jobs(), future,
      policy_options());
  check(cost_slack.selected_index == std::optional<std::size_t>{0} &&
            !cost_slack.wake_ns.has_value(),
        "cost/slack mode fills the release gap with A instead of blocking C");
}

void test_fixed_guard_is_distinct_from_cost_slack_and_plain_edf() {
  const std::vector<ReleaseForecast> future{{100, 2'100, 828, 2}};
  const auto outside_guard = select_release_aware(
      SchedulingPolicy::FixedLookaheadGuard, 0, ready_jobs(), future,
      policy_options());
  check(outside_guard.selected_index == std::optional<std::size_t>{1} &&
            !outside_guard.wake_ns.has_value(),
        "fixed guard keeps plain EDF outside the fixed pre-release guard window");

  const auto inside_guard = select_release_aware(
      SchedulingPolicy::FixedLookaheadGuard, 95, ready_jobs(), future,
      policy_options());
  check(!inside_guard.selected_index.has_value() &&
            inside_guard.wake_ns == std::optional<std::uint64_t>{120},
        "fixed guard idles inside its pre-release window without candidate slack");
}

void test_negative_control_keeps_edf_choice() {
  const std::vector<ReleaseForecast> future{{800, 2'800, 828, 2}};
  for (const auto policy : {SchedulingPolicy::ReleaseAwareEdf,
                            SchedulingPolicy::ReleaseAwareCostSlack}) {
    const auto decision = select_release_aware(policy, 0, ready_jobs(), future,
                                               policy_options());
    check(decision.selected_index == std::optional<std::size_t>{1} &&
              !decision.wake_ns.has_value(),
          "a future release that EDF cannot endanger does not cause idle or reorder");
  }
}

void test_reference_sequences_distinguish_positive_and_negative_cases() {
  const auto positive_batch_c_completion = 1'446 + 828;
  const auto positive_candidate_a_completion = 619;
  const auto positive_candidate_c_completion =
      positive_candidate_a_completion + 828;
  const auto positive_candidate_b_completion =
      positive_candidate_c_completion + 1'446;
  check(positive_batch_c_completion > 2'100 &&
            positive_candidate_a_completion <= 8'000 &&
            positive_candidate_c_completion <= 2'100 &&
            positive_candidate_b_completion <= 5'000,
        "release 100 distinguishes batch EDF B,C,A from feasible A,C,B");

  const auto negative_b_completion = 1'446;
  const auto negative_c_completion = negative_b_completion + 828;
  const auto negative_a_completion = negative_c_completion + 619;
  check(negative_b_completion <= 5'000 &&
            negative_c_completion <= 2'800 &&
            negative_a_completion <= 8'000,
        "release 800 negative control keeps B,C,A feasible without intervention");
}

void test_jitter_and_max_defer_bound_idle() {
  const std::vector<ReleaseForecast> future{{100, 2'100, 828, 2}};
  auto options = policy_options();
  options.max_defer_ns = 50;
  const auto bounded = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 0, ready_jobs(), future, options);
  check(!bounded.selected_index.has_value() &&
            bounded.wake_ns == std::optional<std::uint64_t>{50},
        "maximum defer expires before a later release and bounds starvation");

  const auto fallback = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 50, ready_jobs(), future, options);
  check(fallback.selected_index == std::optional<std::size_t>{0},
        "maximum defer expiration dispatches the oldest ready job");

  const auto jitter_expired = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 120, ready_jobs(), future,
      policy_options());
  check(jitter_expired.selected_index == std::optional<std::size_t>{1},
        "missing forecast arrival cannot spin at its jitter boundary");

  const std::vector<DispatchCandidate> aging_jobs{
      {0, 8'000, 619, 0, 0, 0}, {40, 5'000, 1'446, 1, 40, 1}};
  const auto starvation_fallback = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 50, aging_jobs, future, options);
  check(starvation_fallback.selected_index == std::optional<std::size_t>{0},
        "oldest ready job wins at max defer even when EDF prefers a newer job");
}

void test_most_constrained_latest_start_controls_the_decision() {
  auto options = policy_options();
  options.release_jitter_ns = 1'000;
  const std::vector<ReleaseForecast> future{
      {100, 400, 90, 2},
      {200, 500, 250, 3},
  };
  const std::vector<DispatchCandidate> candidates{{0, 5'000, 350, 0, 0, 0}};
  const auto decision = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 0, candidates, future, options);
  check(!decision.selected_index.has_value() &&
            decision.wake_ns == std::optional<std::uint64_t>{240},
        "both threats choose the minimum guarded latest-start, not earliest deadline");
}

void test_latest_start_bounds_wait_and_expires_threat() {
  const ReleaseAwareOptions options{1'000, 1'000, 0, 500};
  const std::vector<DispatchCandidate> candidates{{0, 5'000, 120, 0, 0, 0}};
  const std::vector<ReleaseForecast> forecasts{{100, 150, 40, 1}};
  const auto waiting = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 0, candidates, forecasts, options);
  check(!waiting.selected_index.has_value() &&
            waiting.wake_ns == std::optional<std::uint64_t>{110},
        "threat wake is bounded by guarded latest-start before jitter or max defer");
  const auto expired = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 110, candidates, forecasts, options);
  check(expired.selected_index == std::optional<std::size_t>{0},
        "forecast is no longer actionable at its guarded latest-start");
}

void test_release_sorted_window_bounds_forecast_traversal() {
  const ReleaseAwareOptions options{1'000, 20, 0, 500};
  const std::vector<DispatchCandidate> candidates{{0, 5'000, 120, 0, 0, 0}};
  std::vector<ReleaseForecast> forecasts{{100, 150, 40, 1}};
  for (std::uint64_t index = 0; index < 10'000; ++index) {
    forecasts.push_back(
        ReleaseForecast{100'000 + index, 200'000 + index, 1, index + 2});
  }
  const auto decision = select_release_aware(
      SchedulingPolicy::ReleaseAwareEdf, 0, candidates, forecasts, options);
  check(decision.forecasts_examined == 1,
        "release-sorted lookahead window examines only forecasts in range");
}

void test_fixed_guard_runtime_boundary_rejects_short_lookahead() {
  RuntimeOptions options;
  options.policy = SchedulingPolicy::FixedLookaheadGuard;
  options.worker_count = 1;
  options.release_aware = ReleaseAwareOptions{10, 0, 11, 500};
  options.release_forecasts = {
      {100, 2'100, 0, 0, JobId{"control", 0, "fixed-bounds"}}};
  VehicleServiceFramework short_horizon(options);
  check(!short_horizon.start(),
        "runtime API rejects fixed-guard lookahead shorter than guard");

  options.release_aware->lookahead_ns = 11;
  VehicleServiceFramework equal_horizon(options);
  check(equal_horizon.start(),
        "runtime API accepts fixed-guard lookahead equal to guard");
  equal_horizon.stop();
}

void test_release_aware_start_rejects_unsafe_configuration() {
  RuntimeOptions options;
  options.policy = SchedulingPolicy::ReleaseAwareEdf;
  options.release_aware = policy_options();
  options.worker_count = 2;
  VehicleServiceFramework multiworker(options);
  check(!multiworker.start(),
        "release-aware policies explicitly reject unsupported multiple workers");

  options.worker_count = 1;
  options.release_aware->lookahead_ns = 0;
  VehicleServiceFramework missing_horizon(options);
  check(!missing_horizon.start(),
        "release-aware policies reject a missing finite lookahead horizon");

  options.release_aware = policy_options();
  options.release_aware->lookahead_ns =
      zonalsdv::sdv::max_release_aware_interval_ns + 1;
  VehicleServiceFramework excessive_horizon(options);
  check(!excessive_horizon.start(),
        "release-aware policies reject lookahead beyond the fixed maximum horizon");

  options.release_aware = policy_options();
  options.release_forecasts = {
      {100, 2'100, 0, 0, JobId{"control", 0, "policy-config"}}};
  VehicleServiceFramework missing_estimate(options);
  check(!missing_estimate.start(),
        "release-aware policies reject a zero forecast cost estimate");

  options.release_forecasts = {
      {100, 2'100, 828, 2, JobId{"control", 0, "policy-config"}},
      {200, 3'000, 500, 2, JobId{"control", 1, "policy-config"}}};
  VehicleServiceFramework duplicate_forecast(options);
  check(!duplicate_forecast.start(),
        "release-aware policies reject duplicate forecast indexes");

  options.release_forecasts = {
      {100, 2'100, 828, 2, JobId{"control", 0, "policy-config"}},
      {200, 3'000, 500, 3, JobId{"control", 0, "policy-config"}}};
  VehicleServiceFramework duplicate_forecast_job(options);
  check(!duplicate_forecast_job.start(),
        "release-aware policies reject duplicate forecast job identities");

  options.release_forecasts = {
      {100, 150, 40, 1, JobId{"control", 1, "guarded-feasibility"}}};
  options.release_aware = ReleaseAwareOptions{1'000, 20, 11, 500};
  VehicleServiceFramework guarded_infeasible(options);
  check(!guarded_infeasible.start(),
        "release-aware policies reject forecasts whose guarded cost exceeds their interval");

  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  options.release_forecasts = {
      {1, maximum, maximum - 50, 1,
       JobId{"control", 1, "guarded-feasibility"}}};
  options.release_aware->guard_ns = 100;
  VehicleServiceFramework overflowing_guarded_cost(options);
  check(!overflowing_guarded_cost.start(),
        "guarded feasibility rejects arithmetic that would overflow an additive check");

  options.release_forecasts = {
      {100, 150, 40, 1, JobId{"control", 1, "guarded-feasibility"}}};
  options.release_aware->guard_ns = 10;
  VehicleServiceFramework guarded_boundary(options);
  check(guarded_boundary.start(),
        "release-aware policies accept guarded cost equal to the forecast interval");
  guarded_boundary.stop();

  options.release_forecasts.clear();
  options.release_forecasts.reserve(
      zonalsdv::sdv::max_release_forecast_count + 1);
  for (std::size_t index = 0;
       index <= zonalsdv::sdv::max_release_forecast_count; ++index) {
    options.release_forecasts.push_back(
        ReleaseForecast{100, 2'100, 828, index});
  }
  VehicleServiceFramework excessive_forecasts(std::move(options));
  check(!excessive_forecasts.start(),
        "release-aware policies enforce the explicit forecast count bound");
}

}

int main() {
  test_positive_release_aware_decisions();
  test_fixed_guard_is_distinct_from_cost_slack_and_plain_edf();
  test_negative_control_keeps_edf_choice();
  test_reference_sequences_distinguish_positive_and_negative_cases();
  test_jitter_and_max_defer_bound_idle();
  test_most_constrained_latest_start_controls_the_decision();
  test_latest_start_bounds_wait_and_expires_threat();
  test_release_sorted_window_bounds_forecast_traversal();
  test_fixed_guard_runtime_boundary_rejects_short_lookahead();
  test_release_aware_start_rejects_unsafe_configuration();
  return failures == 0 ? 0 : 1;
}
