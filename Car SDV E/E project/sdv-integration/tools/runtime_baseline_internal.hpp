#pragma once

#include "cp02/workload.hpp"
#include "sdv/runtime.hpp"
#include "runtime_baseline_samples.hpp"

#include <cstdint>
#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::sdv::baseline {

inline constexpr zonalsdv::common::Nanoseconds scheduled_start_lead_ns = 10'000'000;
inline constexpr zonalsdv::common::Nanoseconds scheduled_setup_guard_ns = 10'000'000;

enum class AdmissionMode {
  PerJob,
  SameReleaseBatch,
};

struct TaskConfig {
  std::string task_id;
  std::uint64_t jobs{};
  std::uint64_t period_ns{};
  std::uint64_t relative_deadline_ns{};
  std::uint64_t phase_ns{};
  std::int32_t priority{};
  std::uint64_t burst_size{1};
  std::uint64_t work_iterations{};
  std::uint64_t estimated_cost_ns{};
};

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
  std::string policy_name;
  zonalsdv::sdv::PolicyIntervention intervention{
      zonalsdv::sdv::PolicyIntervention::None};
  AdmissionMode admission_mode{AdmissionMode::PerJob};
  std::uint64_t lookahead_ns{};
  std::uint64_t release_jitter_ns{};
  std::uint64_t guard_ns{};
  std::uint64_t max_defer_ns{};
  std::uint64_t pcas_budget{3};
  std::uint64_t pcas_prediction_step_budget{10'000};
  std::uint64_t pcas_stale_after_ns{};
  std::optional<std::uint16_t> pcas_confidence_milli;
  bool pcas_forecast_query_cache{false};
  bool pcas_work_diagnostics{false};
  bool pcas_static_periodic_metadata{false};
  bool pcas_incremental_periodic_index{false};
  std::optional<MtsEqLevel> mts_eq_level;
  bool mts_eq_auto_recovery{false};
  std::optional<bool> mts_eq_dual_observation;
  bool tracing_enabled{false};
  std::uint64_t trace_capacity{};
  std::uint64_t seed{};
  std::optional<std::uint64_t> result_freshness_limit_ns;
  std::optional<std::uint64_t> source_sample_period_ns;
  std::optional<std::uint64_t> configured_clock_offset_uncertainty_ns;
  std::optional<std::uint64_t> freshness_uncertainty_limit_ns;
  std::vector<TaskConfig> tasks;
  bool explicit_task_graph{false};
  std::string csv_output_path;
  std::string bundle_output_path;
};

struct CompletionRecord {
  zonalsdv::common::JobRelease release;
  zonalsdv::common::Nanoseconds actual_release_ns;
  std::optional<zonalsdv::common::Nanoseconds> work_start_ns;
  std::optional<zonalsdv::common::Nanoseconds> completion_ns;
  std::optional<zonalsdv::common::Nanoseconds> result_delivery_ns;
  std::optional<zonalsdv::common::Nanoseconds> response_ns;
  std::optional<zonalsdv::common::Nanoseconds> actual_response_ns;
  std::optional<zonalsdv::common::Nanoseconds> enqueue_ns;
  std::optional<zonalsdv::common::Nanoseconds> dequeue_ns;
  std::optional<zonalsdv::common::Nanoseconds> decision_started_ns;
  std::optional<zonalsdv::common::Nanoseconds> decision_completed_ns;
  std::optional<zonalsdv::common::Nanoseconds> decision_duration_ns;
  std::optional<zonalsdv::common::Nanoseconds> worker_start_ns;
  std::optional<zonalsdv::common::Nanoseconds> terminal_ns;
  std::optional<zonalsdv::common::Nanoseconds> trace_terminal_ns;
  std::optional<zonalsdv::common::Nanoseconds> worker_wall_interval_ns;
  std::optional<zonalsdv::common::Nanoseconds> worker_thread_cpu_start_ns;
  std::optional<zonalsdv::common::Nanoseconds> worker_thread_cpu_interval_ns;
  std::optional<std::size_t> worker_index;
  std::optional<std::uint64_t> enqueue_event_sequence;
  std::optional<std::uint64_t> dequeue_event_sequence;
  std::optional<std::uint64_t> worker_start_event_sequence;
  std::optional<std::uint64_t> terminal_event_sequence;
  std::optional<std::uint64_t> enqueue_order;
  std::optional<std::size_t> enqueue_queue_depth;
  std::optional<std::size_t> dequeue_queue_depth;
  std::optional<std::size_t> worker_start_queue_depth;
  std::optional<std::size_t> terminal_queue_depth;
  std::optional<std::size_t> enqueue_active_workers;
  std::optional<std::size_t> dequeue_active_workers;
  std::optional<std::size_t> worker_start_active_workers;
  std::optional<std::size_t> terminal_active_workers;
  std::string stage_status;
  std::int32_t priority{};
  std::uint64_t work_iterations{};
  std::string terminal_status;
  std::uint64_t checksum{};
  std::optional<ResultFreshnessSpec> result_freshness;
  std::optional<FreshnessCheck> result_freshness_check;
};

struct RunSummary {
  std::string run_id;
  std::uint64_t offered;
  RuntimeCounts runtime_counts;
  std::vector<CompletionRecord> records;
  std::vector<DispatchTelemetryEvent> dispatch_events;
  std::vector<SourceGenerationEvent> source_events;
  std::size_t trace_event_count;
  std::uint64_t measured_duration_ns;
  std::uint64_t checksum;
  std::optional<std::size_t> observed_queue_depth_high_water;
  std::string telemetry_status;
  std::optional<std::uint64_t> active_window_start_ns;
  std::optional<std::uint64_t> active_window_end_ns;
  std::optional<std::uint64_t> active_wall_ns;
  std::optional<std::uint64_t> active_process_cpu_ns;
  std::optional<double> active_process_cpu_utilization;
  std::optional<std::uint64_t> active_start_bracket_ns;
  std::optional<std::uint64_t> active_end_bracket_ns;
  std::optional<std::uint64_t> active_total_bracket_skew_ns;
};

enum class TraceCollectionStatus {
  NotStarted,
  Partial,
  Complete,
};

struct PcasWorkRecord {
  std::string run_id;
  std::uint64_t event_sequence;
  PcasWorkDiagnostics work;
};

struct ExecutionResult {
  RuntimeCounts forecast_cache_counts;
  int exit_code{};
  std::string failure;
  std::uint64_t trace_event_count{};
  std::uint64_t trace_loss_count{};
  std::uint64_t dispatch_event_count{};
  std::uint64_t dispatch_selected_event_count{};
  std::uint64_t dispatch_wait_event_count{};
  std::uint64_t dispatch_wait_duration_ns{};
  std::uint64_t dispatch_event_loss_count{};
  std::uint64_t dispatch_clock_unavailable_count{};
  std::uint64_t no_ready_idle_event_count{};
  std::uint64_t no_ready_idle_duration_ns{};
  std::uint64_t no_ready_idle_event_loss_count{};
  std::uint64_t no_ready_idle_clock_unavailable_count{};
  std::uint64_t completed_repetitions{};
  std::uint64_t offered_count{};
  std::uint64_t terminal_conservation_count{};
  std::uint64_t result_fresh_valid_count{};
  std::uint64_t result_fresh_stale_count{};
  std::uint64_t result_fresh_unknown_count{};
  std::uint64_t source_generated_event_count{};
  std::uint64_t source_missed_event_count{};
  std::optional<std::size_t> observed_queue_depth_high_water;
  std::string telemetry_status{"NOT_STARTED"};
  TraceCollectionStatus trace_collection_status{TraceCollectionStatus::NotStarted};
  std::uint64_t active_window_count{};
  std::optional<std::uint64_t> active_first_window_start_ns;
  std::optional<std::uint64_t> active_last_window_end_ns;
  std::uint64_t active_wall_ns{};
  std::uint64_t active_wall_known_count{};
  std::uint64_t active_start_bracket_ns{};
  std::uint64_t active_end_bracket_ns{};
  std::uint64_t active_total_bracket_skew_ns{};
  std::uint64_t active_bracket_known_count{};
  std::uint64_t active_process_cpu_ns{};
  std::uint64_t active_process_cpu_known_count{};
  std::uint64_t active_process_cpu_clock_unavailable_count{};
  std::vector<PcasWorkRecord> pcas_work_records;
};

ExecutionResult run(const Options& options, std::ostream& csv_output,
                    std::ostream& dispatch_output,
                    std::ostream& pcas_dispatch_output,
                    std::ostream& source_output);
bool write_csv_records(const RunSummary& summary, std::ostream& csv_output);
bool write_dispatch_records(const RunSummary& summary,
                            std::ostream& dispatch_output);
bool write_pcas_dispatch_records(const RunSummary& summary,
                                 std::ostream& pcas_dispatch_output);
bool write_source_records(const RunSummary& summary,
                          std::ostream& source_output);
void print_summary(const RunSummary& summary, bool tracing_enabled);

}
