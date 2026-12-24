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
};

[[nodiscard]] std::optional<RunSummary> finalize_run(
    RunCollection collection, std::uint64_t drain_end_ns);

}
