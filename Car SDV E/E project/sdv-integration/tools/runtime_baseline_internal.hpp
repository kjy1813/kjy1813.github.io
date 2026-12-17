#pragma once

#include "cp02/workload.hpp"
#include "sdv/runtime.hpp"

#include <cstdint>
#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::sdv::baseline {

inline constexpr zonalsdv::common::Nanoseconds scheduled_start_lead_ns = 10'000'000;

struct Options {
  std::string run_id;
  std::uint64_t repetitions{};
  std::uint64_t jobs{};
  std::uint64_t work_iterations{};
  std::uint64_t workers{};
  std::uint64_t queue_capacity{};
  std::uint64_t period_ns{};
  std::uint64_t relative_deadline_ns{};
  SchedulingPolicy policy{SchedulingPolicy::Fifo};
  bool tracing_enabled{false};
  std::uint64_t seed{};
  std::string csv_output_path;
  std::string bundle_output_path;
};

struct CompletionRecord {
  zonalsdv::common::JobRelease release;
  zonalsdv::common::Nanoseconds actual_release_ns;
  std::optional<zonalsdv::common::Nanoseconds> work_start_ns;
  std::optional<zonalsdv::common::Nanoseconds> completion_ns;
  std::optional<zonalsdv::common::Nanoseconds> response_ns;
  std::optional<zonalsdv::common::Nanoseconds> actual_response_ns;
  std::string terminal_status;
  std::uint64_t checksum;
};

struct RunSummary {
  std::string run_id;
  std::uint64_t offered;
  RuntimeCounts runtime_counts;
  std::vector<CompletionRecord> records;
  std::size_t trace_event_count;
  std::uint64_t measured_duration_ns;
  std::uint64_t checksum;
};

enum class TraceCollectionStatus {
  NotStarted,
  Partial,
  Complete,
};

struct ExecutionResult {
  int exit_code{};
  std::string failure;
  std::uint64_t trace_event_count{};
  std::uint64_t trace_loss_count{};
  std::uint64_t completed_repetitions{};
  TraceCollectionStatus trace_collection_status{TraceCollectionStatus::NotStarted};
};

ExecutionResult run(const Options& options, std::ostream& csv_output);
bool write_csv_records(const RunSummary& summary, std::ostream& csv_output);
void print_summary(const RunSummary& summary, bool tracing_enabled);

}
