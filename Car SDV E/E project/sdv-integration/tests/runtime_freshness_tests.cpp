#include "sdv/runtime.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TerminalReason;
using zonalsdv::common::TerminalStatus;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::FreshnessOutcome;
using zonalsdv::sdv::FreshnessUnknownReason;
using zonalsdv::sdv::ResultFreshnessSpec;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SyntheticSourceSample;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::evaluate_result_freshness;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

struct ScenarioResult {
  zonalsdv::sdv::RuntimeCounts counts;
  zonalsdv::common::TerminalOutcome terminal;
  std::optional<zonalsdv::sdv::FreshnessCheck> freshness;
};

ScenarioResult run_scenario(
    const std::uint64_t completion_ns,
    const std::optional<std::uint64_t> uncertainty_limit_ns,
    const bool configured) {
  std::atomic<std::uint64_t> now_ns{100};
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.monotonic_clock = [&] { return now_ns.load(); };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("cpu", [&](const RuntimeRequest&) {
          now_ns.store(completion_ns);
        }) && runtime.start(),
        "freshness scenario starts");

  RuntimeRequest request{
      JobRelease{JobId{"A", 0, "freshness-run"}, 100, 1'000,
                 std::nullopt},
      100, 0};
  if (configured) {
    request.result_freshness = ResultFreshnessSpec{
        SyntheticSourceSample{"synthetic-A", "synthetic.input", 0, 100,
                              "CLOCK_MONOTONIC:process"},
        "CLOCK_MONOTONIC:process", 5, 1, uncertainty_limit_ns};
  }
  check(runtime.dispatch("cpu", std::move(request)) == DispatchResult::Accepted,
        "freshness request is accepted");
  check(runtime.wait_idle(std::chrono::milliseconds{200}),
        "freshness request reaches one terminal outcome");
  runtime.stop();

  const auto terminals = runtime.terminal_outcomes();
  const auto checks = runtime.freshness_checks_snapshot();
  check(terminals.size() == 1,
        "freshness scenario conserves its offered release");
  return ScenarioResult{runtime.counts(), terminals.front(),
                        checks.empty()
                            ? std::nullopt
                            : std::optional<zonalsdv::sdv::FreshnessCheck>{
                                  checks.front()}};
}

void test_result_freshness_terminal_matrix() {
  const auto fresh = run_scenario(105, 1, true);
  check(fresh.counts.result_fresh_valid == 1 &&
            fresh.counts.result_fresh_stale == 0 &&
            fresh.counts.result_fresh_unknown == 0 &&
            fresh.terminal.status == TerminalStatus::CompletedOnTime &&
            fresh.terminal.result_delivery_ns == 105 && fresh.freshness &&
            fresh.freshness->outcome == FreshnessOutcome::Valid &&
            fresh.freshness->age_ns == 5,
        "age at the 5 ns limit is fresh and delivered");

  const auto stale = run_scenario(106, 1, true);
  check(stale.counts.result_fresh_valid == 0 &&
            stale.counts.result_fresh_stale == 1 &&
            stale.counts.result_fresh_unknown == 0 &&
            stale.counts.expired_after_work == 1 &&
            stale.terminal.status == TerminalStatus::Expired &&
            stale.terminal.reason == TerminalReason::ResultFreshnessLimit &&
            !stale.terminal.result_delivery_ns && stale.freshness &&
            stale.freshness->outcome == FreshnessOutcome::Stale &&
            stale.freshness->age_ns == 6,
        "age beyond the limit is stale without valid delivery");

  const auto unknown = run_scenario(104, std::nullopt, true);
  check(unknown.counts.result_fresh_valid == 0 &&
            unknown.counts.result_fresh_stale == 0 &&
            unknown.counts.result_fresh_unknown == 1 &&
            unknown.counts.dropped == 1 &&
            unknown.terminal.status == TerminalStatus::Dropped &&
            unknown.terminal.reason == TerminalReason::ResultClockUnknown &&
            !unknown.terminal.result_delivery_ns && unknown.freshness &&
            unknown.freshness->outcome == FreshnessOutcome::Unknown &&
            unknown.freshness->unknown_reason ==
                FreshnessUnknownReason::ClockUncertaintyInsufficient &&
            !unknown.freshness->age_ns,
        "absent uncertainty limit is unknown rather than fresh or stale");
}

void test_unconfigured_runtime_behavior_is_preserved() {
  const auto result = run_scenario(900, std::nullopt, false);
  check(result.counts.completed_on_time == 1 &&
            result.counts.result_fresh_valid == 0 &&
            result.counts.result_fresh_stale == 0 &&
            result.counts.result_fresh_unknown == 0 &&
            result.terminal.status == TerminalStatus::CompletedOnTime &&
            result.terminal.result_delivery_ns == 900 && !result.freshness,
        "unconfigured runtime keeps deadline-only completion behavior");
}

void test_excessive_clock_uncertainty_is_unknown() {
  const JobId id{"A", 0, "freshness-run"};
  const ResultFreshnessSpec spec{
      SyntheticSourceSample{"synthetic-A", "synthetic.input", 0, 100,
                            "CLOCK_MONOTONIC:process"},
      "CLOCK_MONOTONIC:process", 5, 2, 1};
  const auto freshness_check = evaluate_result_freshness(id, spec, 104);
  check(freshness_check.outcome == FreshnessOutcome::Unknown &&
            !freshness_check.age_ns && freshness_check.unknown_reason ==
                FreshnessUnknownReason::ClockUncertaintyInsufficient,
        "clock uncertainty above its configured limit is unknown");

  const ResultFreshnessSpec boundary_spec{
      SyntheticSourceSample{"synthetic-A", "synthetic.input", 9, 100,
                            "CLOCK_MONOTONIC:process"},
      "CLOCK_MONOTONIC:process", 5, 1, 1};
  const auto boundary_check =
      evaluate_result_freshness(id, boundary_spec, 105);
  check(boundary_check.outcome == FreshnessOutcome::Valid &&
            boundary_check.age_ns == 5,
        "configured uncertainty equal to its limit permits age evaluation");
}

void test_incomparable_clock_domain_reaches_unknown_terminal() {
  std::atomic<std::uint64_t> now_ns{100};
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  options.monotonic_clock = [&] { return now_ns.load(); };
  VehicleServiceFramework runtime(options);
  check(runtime.register_service("cpu", [&](const RuntimeRequest&) {
          now_ns.store(110);
        }) && runtime.start(),
        "incomparable-domain scenario starts");

  RuntimeRequest request{
      JobRelease{JobId{"A", 0, "domain-run"}, 100, 1'000, std::nullopt},
      100, 0};
  request.result_freshness = ResultFreshnessSpec{
      SyntheticSourceSample{"synthetic-A", "synthetic.input", 7, 10'000,
                            "REMOTE_EPOCH"},
      "CLOCK_MONOTONIC:process", 5, 0, 0};

  check(runtime.dispatch("cpu", std::move(request)) == DispatchResult::Accepted,
        "incomparable-domain request reaches freshness evaluation");
  check(runtime.wait_idle(std::chrono::milliseconds{200}),
        "incomparable-domain request reaches a terminal outcome");
  runtime.stop();
  const auto terminals = runtime.terminal_outcomes();
  const auto checks = runtime.freshness_checks_snapshot();
  check(terminals.size() == 1 && checks.size() == 1 &&
            terminals.front().status == TerminalStatus::Dropped &&
            terminals.front().reason == TerminalReason::ResultClockUnknown &&
            checks.front().outcome == FreshnessOutcome::Unknown &&
            checks.front().unknown_reason ==
                FreshnessUnknownReason::ClockDomainIncomparable,
        "unrelated clock epochs classify unknown without raw comparison");
}

}

int main() {
  test_result_freshness_terminal_matrix();
  test_excessive_clock_uncertainty_is_unknown();
  test_incomparable_clock_domain_reaches_unknown_terminal();
  test_unconfigured_runtime_behavior_is_preserved();
  return failures == 0 ? 0 : 1;
}
