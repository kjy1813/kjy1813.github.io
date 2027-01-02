#include "runtime_baseline_collection.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TerminalOutcome;
using zonalsdv::common::TerminalStatus;
using zonalsdv::sdv::RuntimeCounts;
using zonalsdv::sdv::ClockComparisonStatus;
using zonalsdv::sdv::FreshnessCheck;
using zonalsdv::sdv::FreshnessOutcome;
using zonalsdv::sdv::ResultFreshnessSpec;
using zonalsdv::sdv::SyntheticSourceSample;
using zonalsdv::sdv::baseline::CompletionRecord;
using zonalsdv::sdv::baseline::RunCollection;
using zonalsdv::sdv::baseline::SourceEventStatus;
using zonalsdv::sdv::baseline::SourceGenerationEvent;
using zonalsdv::sdv::baseline::finalize_run;
using zonalsdv::sdv::baseline::make_active_execution_metrics;
using ProcessCpuEndpoint =
    zonalsdv::sdv::baseline::RunCollection::ProcessCpuEndpoint;

int failures = 0;

std::optional<zonalsdv::sdv::baseline::RunSummary> finalize(
    RunCollection collection, const std::uint64_t drain_end_ns = 50) {
  return finalize_run(std::move(collection), drain_end_ns);
}

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

CompletionRecord record(const std::uint64_t sequence) {
  CompletionRecord value;
  value.release = JobRelease{JobId{"control", sequence, "collection-run"},
                             1, 100, std::nullopt};
  value.actual_release_ns = 1;
  return value;
}

TerminalOutcome outcome(const std::uint64_t sequence) {
  return TerminalOutcome{JobId{"control", sequence, "collection-run"},
                         TerminalStatus::CompletedOnTime, std::nullopt,
                         10, 10, 10};
}

SyntheticSourceSample source_sample(const std::uint64_t sequence = 0,
                                    const std::uint64_t timestamp_ns = 2) {
  return SyntheticSourceSample{"synthetic-source-control", "synthetic.input",
                                sequence, timestamp_ns,
                               "CLOCK_MONOTONIC:runtime_baseline-process"};
}

SourceGenerationEvent source_event(const std::uint64_t event_sequence = 0) {
  return SourceGenerationEvent{event_sequence,
                               "synthetic-source-control",
                               "synthetic.input",
                               0,
                               1,
                               2,
                               2,
                               1,
                               SourceEventStatus::Generated};
}

RunCollection freshness_collection() {
  auto completion = record(0);
  completion.actual_release_ns = 5;
  completion.result_freshness = ResultFreshnessSpec{
      source_sample(), "CLOCK_MONOTONIC:runtime_baseline-process", 10, 0, 0};
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(std::move(completion));
  RuntimeCounts counts;
  counts.completed_on_time = 1;
  counts.result_fresh_valid = 1;
  RunCollection collection{
      "collection-run", 1, false, 1, std::move(records),
      {{{"control", 0}, 0}}, {outcome(0)}, {}, {}, counts};
  collection.freshness_checks.push_back(FreshnessCheck{
      JobId{"control", 0, "collection-run"},
      source_sample(),
      "CLOCK_MONOTONIC:runtime_baseline-process",
      ClockComparisonStatus::SameDomain,
      10,
      10,
      0,
      0,
      8,
      FreshnessOutcome::Valid,
      std::nullopt});
  collection.source_sample_period_ns = 10;
  return collection;
}

RunCollection two_tick_collection() {
  auto collection = freshness_collection();
  auto& completion = *collection.records.front();
  completion.release.release_ns = 11;
  completion.actual_release_ns = 15;
  collection.outcomes.front().work_completion_ns = 20;
  collection.outcomes.front().result_delivery_ns = 20;
  collection.outcomes.front().terminal_ns = 20;
  collection.freshness_checks.front().check_timestamp_ns = 20;
  auto second = source_event(1);
  second.source_sequence = 1;
  second.scheduled_generation_ns = 11;
  second.observation_timestamp_ns = 12;
  second.generation_timestamp_ns = 12;
  second.generation_lateness_ns = 1;
  collection.source_events = {source_event(), std::move(second)};
  return collection;
}

void test_duplicate_terminal_identity_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  records.emplace_back(record(1));
  RunCollection collection{
      "collection-run", 2, false, 1, std::move(records),
      {{{"control", 0}, 0}, {{"control", 1}, 1}},
      {outcome(0), outcome(0)}, {}, {}, RuntimeCounts{}};
  check(!finalize(std::move(collection)).has_value(),
        "duplicate terminal identity fails collection closed");
}

void test_active_metrics_math_and_utilization() {
  const auto metrics = make_active_execution_metrics(
      ProcessCpuEndpoint{100, 1'000, 110},
      ProcessCpuEndpoint{290, 1'200, 300});
  check(metrics.has_value() && metrics->wall_ns == 200 &&
            metrics->wall_start_ns == 100 && metrics->wall_end_ns == 300 &&
            metrics->process_cpu_ns == 200 &&
            metrics->process_cpu_utilization == 1.0 &&
            metrics->start_bracket_ns == 10 && metrics->end_bracket_ns == 10 &&
            metrics->total_bracket_skew_ns == 20,
        "active metrics use checked outer wall bracket and CPU deltas");
}

void test_active_metrics_clock_unavailable_is_unknown() {
  const auto metrics = make_active_execution_metrics(
      ProcessCpuEndpoint{100, std::nullopt, 110},
      ProcessCpuEndpoint{290, 1'200, 300});
  check(metrics.has_value() && metrics->wall_ns == 200 &&
            !metrics->process_cpu_ns.has_value() &&
            !metrics->process_cpu_utilization.has_value(),
        "active process CPU is unknown when an endpoint is unavailable");
}

void test_active_metrics_negative_delta_is_rejected_or_unknown() {
  const auto wall_invalid = make_active_execution_metrics(
      ProcessCpuEndpoint{300, 1'000, 310},
      ProcessCpuEndpoint{100, 1'200, 110});
  const auto cpu_invalid = make_active_execution_metrics(
      ProcessCpuEndpoint{100, 1'200, 110},
      ProcessCpuEndpoint{290, 1'000, 300});
  check(wall_invalid.has_value() && !wall_invalid->wall_ns,
        "active wall clock reversal becomes unknown");
  check(cpu_invalid.has_value() && !cpu_invalid->process_cpu_ns.has_value(),
        "active process CPU reversal is retained as unknown");
}

void test_active_metrics_missing_wall_endpoint_is_unknown() {
  const auto metrics = make_active_execution_metrics(
      ProcessCpuEndpoint{std::nullopt, 1'000, 110},
      ProcessCpuEndpoint{290, 1'200, 300});
  check(metrics.has_value() && !metrics->wall_ns.has_value() &&
            !metrics->process_cpu_utilization.has_value(),
        "active utilization is unknown when a monotonic bracket endpoint is missing");
}

void test_invalid_clock_interval_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  RunCollection collection{
      "collection-run", 1, false,
      std::numeric_limits<std::uint64_t>::max(), std::move(records),
      {{{"control", 0}, 0}}, {outcome(0)}, {}, {}, RuntimeCounts{}};
  check(!finalize(std::move(collection),
                  std::numeric_limits<std::uint64_t>::max()).has_value(),
        "invalid collection clock interval fails closed");
}

void test_invalid_terminal_clock_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  auto invalid_outcome = outcome(0);
  invalid_outcome.terminal_ns = 0;
  RunCollection collection{
      "collection-run", 1, false, 1, std::move(records),
      {{{"control", 0}, 0}}, {invalid_outcome}, {}, {}, RuntimeCounts{}};
  check(!finalize(std::move(collection)).has_value(),
        "terminal timestamp before actual release fails collection closed");
}

void test_missing_consumed_source_event_fails_closed() {
  check(!finalize(freshness_collection()).has_value(),
        "consumed source without a generated event fails collection closed");
}

void test_duplicate_consumed_source_event_fails_closed() {
  auto collection = freshness_collection();
  collection.source_events = {source_event(0), source_event(1)};
  check(!finalize(std::move(collection)).has_value(),
        "consumed source matching two generated events fails collection closed");
}

void test_source_event_sequence_gap_fails_closed() {
  auto collection = freshness_collection();
  collection.source_events = {source_event(1)};
  check(!finalize(std::move(collection)).has_value(),
        "non-conserved source event sequence fails collection closed");
}

void test_source_tick_schedule_gap_fails_closed() {
  auto collection = freshness_collection();
  auto event = source_event();
  event.scheduled_generation_ns = 2;
  event.generation_lateness_ns = 0;
  collection.source_events = {std::move(event)};
  check(!finalize(std::move(collection)).has_value(),
        "non-conserved source tick schedule fails collection closed");
}

void test_exact_consumed_source_event_is_retained() {
  auto collection = freshness_collection();
  collection.source_events = {source_event()};
  const auto summary = finalize(std::move(collection));
  check(summary.has_value() && summary->source_events.size() == 1 &&
             summary->source_events.front().event_sequence == 0,
        "exact generated source mapping is retained in the summary");
  check(summary.has_value() && summary->measured_duration_ns == 49,
        "explicit drain endpoint defines measured duration");
}

void test_consumed_source_must_be_latest_before_actual_release() {
  auto collection = two_tick_collection();
  check(!finalize(std::move(collection)).has_value(),
        "historical generated source is rejected when a newer sample existed");
}

void test_source_observations_must_be_monotonic() {
  auto collection = two_tick_collection();
  auto latest = source_sample(1, 12);
  collection.records.front()->result_freshness->source = latest;
  collection.freshness_checks.front().source = std::move(latest);
  collection.source_events.front().observation_timestamp_ns = 20;
  collection.source_events.front().generation_timestamp_ns = 20;
  collection.source_events.front().generation_lateness_ns = 19;
  check(!finalize(std::move(collection)).has_value(),
        "decreasing source observation timestamps fail collection closed");
}

}

int main() {
  test_active_metrics_math_and_utilization();
  test_active_metrics_clock_unavailable_is_unknown();
  test_active_metrics_negative_delta_is_rejected_or_unknown();
  test_active_metrics_missing_wall_endpoint_is_unknown();
  test_duplicate_terminal_identity_fails_closed();
  test_invalid_clock_interval_fails_closed();
  test_invalid_terminal_clock_fails_closed();
  test_missing_consumed_source_event_fails_closed();
  test_duplicate_consumed_source_event_fails_closed();
  test_source_event_sequence_gap_fails_closed();
  test_source_tick_schedule_gap_fails_closed();
  test_exact_consumed_source_event_is_retained();
  test_consumed_source_must_be_latest_before_actual_release();
  test_source_observations_must_be_monotonic();
  return failures == 0 ? 0 : 1;
}
