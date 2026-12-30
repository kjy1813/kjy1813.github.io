#pragma once

#include "runtime_baseline_internal.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace zonalsdv::sdv::baseline {

struct RunCollection {
  std::string run_id;
  std::uint64_t offered;
  bool tracing_enabled;
  std::uint64_t start_ns;
  std::vector<std::optional<CompletionRecord>> records;
  std::map<std::pair<std::string, std::uint64_t>, std::size_t> record_indexes;
  std::vector<zonalsdv::common::TerminalOutcome> outcomes;
  std::vector<TraceEvent> trace;
  std::vector<DispatchTelemetryEvent> dispatch_events;
  RuntimeCounts runtime_counts;
  std::vector<FreshnessCheck> freshness_checks{};
  std::vector<SourceGenerationEvent> source_events{};
  std::optional<std::uint64_t> source_sample_period_ns{};
  struct ProcessCpuEndpoint {
    std::optional<std::uint64_t> wall_before_ns;
    std::optional<std::uint64_t> process_cpu_ns;
    std::optional<std::uint64_t> wall_after_ns;
  } active_start_endpoint{}, active_end_endpoint{};
};

struct ActiveExecutionMetrics {
  std::optional<std::uint64_t> wall_start_ns;
  std::optional<std::uint64_t> wall_end_ns;
  std::optional<std::uint64_t> wall_ns;
  std::optional<std::uint64_t> process_cpu_ns;
  std::optional<double> process_cpu_utilization;
  std::optional<std::uint64_t> start_bracket_ns;
  std::optional<std::uint64_t> end_bracket_ns;
  std::optional<std::uint64_t> total_bracket_skew_ns;
};

[[nodiscard]] std::optional<ActiveExecutionMetrics> make_active_execution_metrics(
    const RunCollection::ProcessCpuEndpoint& start,
    const RunCollection::ProcessCpuEndpoint& end);

[[nodiscard]] std::optional<RunSummary> finalize_run(
    RunCollection collection, std::uint64_t drain_end_ns);

}
