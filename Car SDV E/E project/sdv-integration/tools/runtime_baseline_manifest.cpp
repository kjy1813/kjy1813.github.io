#include "runtime_baseline_manifest.hpp"

#include "runtime_baseline_build_provenance.hpp"

#include <iomanip>
#include <sstream>

namespace zonalsdv::sdv::baseline {
namespace {

std::string json_string(const std::string_view value) {
  std::ostringstream output;
  output << '"';
  for (const unsigned char byte : value) {
    switch (byte) {
      case '"': output << "\\\""; break;
      case '\\': output << "\\\\"; break;
      case '\b': output << "\\b"; break;
      case '\f': output << "\\f"; break;
      case '\n': output << "\\n"; break;
      case '\r': output << "\\r"; break;
      case '\t': output << "\\t"; break;
      default:
        if (byte < 0x20 || byte >= 0x80) {
          output << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                 << static_cast<unsigned int>(byte) << std::dec;
        } else {
          output << static_cast<char>(byte);
        }
    }
  }
  output << '"';
  return output.str();
}

std::string policy_name(const SchedulingPolicy policy) {
  switch (policy) {
    case SchedulingPolicy::Fifo: return "fifo";
    case SchedulingPolicy::StaticPriority: return "static-priority";
    case SchedulingPolicy::EarliestDeadlineFirst: return "edf";
    case SchedulingPolicy::FixedLookaheadGuard: return "fixed-guard";
    case SchedulingPolicy::ReleaseAwareEdf: return "release-edf";
    case SchedulingPolicy::ReleaseAwareCostSlack: return "cost-slack";
    case SchedulingPolicy::Pcas: return "pcas";
  }
  return "UNKNOWN";
}

std::string intervention_name(const zonalsdv::sdv::PolicyIntervention intervention) {
  using zonalsdv::sdv::PolicyIntervention;
  switch (intervention) {
    case PolicyIntervention::None: return "none";
    case PolicyIntervention::PcasNoCounterfactual: return "pcas-no-counterfactual";
    case PolicyIntervention::PcasNoRiskGate: return "pcas-no-risk-gate";
    case PolicyIntervention::PcasNoAlternative: return "pcas-no-alternative";
    case PolicyIntervention::PcasNoWait: return "pcas-no-wait";
    case PolicyIntervention::FixedGuardSuppressWait: return "fixed-guard-no-wait";
  }
  return "UNKNOWN";
}

std::string admission_mode_name(const AdmissionMode admission_mode) {
  switch (admission_mode) {
    case AdmissionMode::PerJob: return "per-job";
    case AdmissionMode::SameReleaseBatch: return "same-release-batch";
  }
  return "UNKNOWN";
}

std::string render_argv(const std::vector<std::string>& argv) {
  std::ostringstream output;
  for (std::size_t index = 0; index < argv.size(); ++index) {
    if (index != 0) output << ", ";
    output << json_string(argv[index]);
  }
  return output.str();
}

std::string render_argv_hex(const std::vector<std::string>& argv) {
  std::ostringstream output;
  for (std::size_t index = 0; index < argv.size(); ++index) {
    if (index != 0) output << ", ";
    output << '"' << std::hex << std::setfill('0');
    for (const unsigned char byte : argv[index]) {
      output << std::setw(2) << static_cast<unsigned int>(byte);
    }
    output << std::dec << '"';
  }
  return output.str();
}

std::string optional_json_string(const std::string& value) {
  return value.empty() ? "null" : json_string(value);
}

std::string optional_json_uint64(
    const std::optional<std::uint64_t>& value) {
  return value ? std::to_string(*value) : "null";
}

std::string trace_collection_status(const ExecutionResult* execution) {
  if (execution == nullptr) return "PENDING";
  switch (execution->trace_collection_status) {
    case TraceCollectionStatus::NotStarted: return "NOT_STARTED";
    case TraceCollectionStatus::Partial: return "PARTIAL";
    case TraceCollectionStatus::Complete: return "COMPLETE";
  }
  return "UNKNOWN";
}

std::string render_tasks(const std::vector<TaskConfig>& tasks) {
  std::ostringstream output;
  output << "[\n";
  for (std::size_t index = 0; index < tasks.size(); ++index) {
    const auto& task = tasks[index];
    output << "    {\"task_id\": " << json_string(task.task_id)
           << ", \"jobs\": " << task.jobs
           << ", \"period_ns\": " << task.period_ns
           << ", \"relative_deadline_ns\": " << task.relative_deadline_ns
           << ", \"phase_ns\": " << task.phase_ns
           << ", \"priority\": " << task.priority
           << ", \"burst_size\": " << task.burst_size
            << ", \"work_iterations\": " << task.work_iterations
            << ", \"estimated_cost_ns\": " << task.estimated_cost_ns << '}';
    if (index + 1 != tasks.size()) output << ',';
    output << '\n';
  }
  output << "  ]";
  return output.str();
}

}

std::string render_normalized_config(const RunBundle& bundle) {
  const auto& options = bundle.options;
  std::ostringstream output;
  output << "{\n"
         << "  \"run_id\": " << json_string(options.run_id) << ",\n"
         << "  \"repetitions\": " << options.repetitions << ",\n"
         << "  \"jobs\": " << options.jobs << ",\n"
         << "  \"work_iterations\": " << options.work_iterations << ",\n"
         << "  \"workers\": " << options.workers << ",\n"
         << "  \"queue_capacity\": " << options.queue_capacity << ",\n"
          << "  \"policy\": " << json_string(policy_name(options.policy)) << ",\n"
          << "  \"policy_name\": " << json_string(options.policy_name) << ",\n"
          << "  \"policy_intervention\": "
          << json_string(intervention_name(options.intervention)) << ",\n"
          << "  \"admission_mode\": "
          << json_string(admission_mode_name(options.admission_mode)) << ",\n"
          << "  \"lookahead_ns\": " << options.lookahead_ns << ",\n"
          << "  \"release_jitter_ns\": " << options.release_jitter_ns << ",\n"
          << "  \"guard_ns\": " << options.guard_ns << ",\n"
          << "  \"max_defer_ns\": " << options.max_defer_ns << ",\n"
           << "  \"pcas_counterfactual_budget\": " << options.pcas_budget << ",\n"
           << "  \"pcas_prediction_step_budget\": "
           << options.pcas_prediction_step_budget << ",\n"
           << "  \"pcas_work_diagnostics\": "
           << (options.pcas_work_diagnostics ? "true" : "false") << ",\n"
           << "  \"pcas_forecast_query_cache\": "
           << (options.pcas_forecast_query_cache ? "true" : "false") << ",\n"
           << "  \"pcas_static_periodic_metadata\": "
           << (options.pcas_static_periodic_metadata ? "true" : "false") << ",\n"
           << "  \"pcas_incremental_periodic_index\": "
             << (options.pcas_incremental_periodic_index ? "true" : "false") << ",\n";
  if (options.mts_eq_level || options.mts_eq_dual_observation) {
    output << "  \"mts_eq_level\": "
           << (options.mts_eq_level ? std::to_string(static_cast<int>(*options.mts_eq_level)) : "null") << ",\n"
           << "  \"mts_eq_auto_recovery\": "
           << (options.mts_eq_auto_recovery ? "true" : "false") << ",\n"
           << "  \"mts_eq_dual_observation\": "
           << (options.mts_eq_dual_observation ? (*options.mts_eq_dual_observation ? "true" : "false") : "null") << ",\n";
  }
  output << "  \"pcas_forecast_stale_after_ns\": " << options.pcas_stale_after_ns << ",\n"
          << "  \"pcas_confidence_milli\": "
          << (options.pcas_confidence_milli
                  ? std::to_string(*options.pcas_confidence_milli)
                  : std::string{"null"}) << ",\n"
          << "  \"pcas_confidence_semantics\": \"CONFIGURED_UNVERIFIED; no measured calibration evidence is implied\",\n"
          << "  \"pcas_minimum_confidence_milli\": 1000,\n"
          << "  \"pcas_confidence_gate_semantics\": \"fixed runtime acceptance threshold; configured confidence below 1000 is FORECAST_UNCERTAIN\",\n"
           << "  \"estimated_cost_semantics\": \"configured_not_measured_execution\",\n"
           << "  \"policy_cost_basis\": "
           << json_string(options.policy == SchedulingPolicy::FixedLookaheadGuard
                              ? "fixed_release_guard_without_cost_estimates"
                              : "configured_estimated_cost") << ",\n"
             << "  \"decision_duration_semantics\": \"under_lock_next_dispatch_only\",\n"
           << "  \"measurement_window\": \"timeline anchor to monotonic sample immediately after successful wait_idle; excludes stop, snapshots, collection validation, and serialization\",\n"
           << "  \"active_process_cpu_window\": \"CLOCK_PROCESS_CPUTIME_ID delta paired with an outer CLOCK_MONOTONIC bracket: monotonic immediately before and after each CPU endpoint; bracket widths are skew, endpoints are not simultaneous; UNKNOWN on missing endpoint\",\n"
             << "  \"worker_interval_boundaries\": \"wall and CLOCK_THREAD_CPUTIME_ID endpoints are paired at handler entry and immediately after handler return before freshness and terminal bookkeeping\",\n"
             << "  \"decision_duration_boundaries\": \"start after worker wait reacquires runtime mutex; end immediately after next_dispatch; excludes pre-lock wait, dequeue mutation, tracing, and handler\",\n"
             << "  \"dispatch_wait_semantics\": \"WAIT is a policy decision with candidates and a requested wake; it is not no-ready worker idle\",\n"
             << "  \"no_ready_idle_semantics\": \"NO_READY_IDLE begins only when the queue is empty; timestamps are sampled under the runtime mutex immediately before condition-variable wait atomically unlocks and immediately after wait reacquires the mutex; duration includes wake and lock reacquisition but excludes decision and handler execution\",\n"
            << "  \"stage_timestamp_boundaries\": \"dequeue after selected queue removal; start after TTL check immediately before handler; TTL evaluated at post-removal dequeue time\",\n"
            << "  \"fixed_guard_bounds\": \"lookahead_ns must be greater than or equal to guard_ns\",\n"
           << "  \"individual_feasibility_guarantee\": false,\n"
         << "  \"seed\": " << options.seed << ",\n"
         << "  \"result_freshness_limit_ns\": "
         << optional_json_uint64(options.result_freshness_limit_ns) << ",\n"
         << "  \"source_sample_period_ns\": "
         << optional_json_uint64(options.source_sample_period_ns) << ",\n"
         << "  \"startup_setup_guard_ns\": " << scheduled_setup_guard_ns
         << ",\n"
         << "  \"startup_setup_gate\": \"run rejected unless all policy, forecast, index, and source setup completes no later than the guarded timeline boundary; workers remain paused until that boundary and release must complete before the first scheduled job\",\n"
         << "  \"configured_clock_offset_uncertainty_ns\": "
         << optional_json_uint64(
                options.configured_clock_offset_uncertainty_ns) << ",\n"
         << "  \"freshness_uncertainty_limit_ns\": "
         << optional_json_uint64(options.freshness_uncertainty_limit_ns)
         << ",\n"
       << "  \"source_sample_generation\": \"fixed-period producer timeline rooted at a fixed guarded boundary after worker readiness; all policy, forecast, index, and source setup must complete before that boundary; generation_timestamp_ns is observed CLOCK_MONOTONIC time and is never inferred from scheduled or actual release\",\n"
         << "  \"source_sample_missed_event_policy\": \"each skipped scheduled tick through the final release horizon is retained as MISSED without a fabricated sample; one GENERATED tick at or before that horizon records the observed wake timestamp; no event is emitted beyond the horizon\",\n"
         << "  \"source_sample_stream_equivalence\": \"same configured period and deterministic task/source/signal identities across policies; absolute generation timestamps and misses are per-run observations\",\n"
         << "  \"freshness_contract_scope\": \"same-domain RESULT freshness subset of CP-02; cross-domain conversion and full freshness_checks.csv linkage are not implemented\",\n"
         << "  \"seed_rule\": \"base seed + merged release-plan index + repetition + 1\",\n"
         << "  \"workload\": \"deterministic synthetic CPU loop\",\n"
         << "  \"task_graph_mode\": "
         << json_string(options.explicit_task_graph ? "explicit --task graph"
                                                    : "positional single-task compatibility")
         << ",\n"
         << "  \"release_model\": \"burst groups at phase + group_index * period\",\n"
         << "  \"task_graph\": " << render_tasks(options.tasks) << ",\n"
         << "  \"period_ns\": " << options.period_ns << ",\n"
         << "  \"relative_deadline_ns\": " << options.relative_deadline_ns << ",\n"
         << "  \"affinity_mode\": \"inherited; not changed by runtime_baseline\",\n"
         << "  \"observed_cpu_list\": " << json_string(bundle.affinity_cpu_list) << ",\n"
         << "  \"tracing_enabled\": " << (options.tracing_enabled ? "true" : "false") << ",\n"
         << "  \"trace_capacity\": " << options.trace_capacity << ",\n"
         << "  \"timestamp_instrumentation_mode\": \"enqueue/dequeue/start/terminal and decision bounds sampled while holding runtime mutex; sampling overhead included\",\n"
         << "  \"clock_source_api\": \"clock_gettime(CLOCK_MONOTONIC)\",\n"
         << "  \"csv_output_path\": " << optional_json_string(options.csv_output_path) << ",\n"
         << "  \"bundle_output_path\": " << json_string(bundle.directory_path) << "\n"
         << '}';
  return output.str();
}

std::string render_manifest(const RunBundle& bundle,
                            const ManifestCompletion& completion) {
  const auto& options = bundle.options;
  const auto normalized_config = render_normalized_config(bundle);
  const auto trace_status = trace_collection_status(completion.execution);
  std::ostringstream output;
  output << "{\n"
         << "  \"schema_version\": 2,\n"
         << "  \"template\": false,\n"
          << "  \"run_id\": " << json_string(options.run_id) << ",\n"
          << "  \"admission_mode\": "
          << json_string(admission_mode_name(options.admission_mode)) << ",\n"
          << "  \"policy_name\": " << json_string(options.policy_name) << ",\n"
          << "  \"policy_intervention\": "
          << json_string(intervention_name(options.intervention)) << ",\n"
         << "  \"status\": " << json_string(completion.status) << ",\n"
         << "  \"exit_code\": ";
  if (completion.exit_code.has_value()) output << *completion.exit_code;
  else output << "null";
  output << ",\n  \"start_time_utc\": " << json_string(bundle.start_time_utc)
         << ",\n  \"end_time_utc\": "
         << (completion.end_time.empty() ? "null" : json_string(completion.end_time))
         << ",\n  \"evidence_class\": \"MEASURED_SYNTHETIC_CPU_WORKLOAD\",\n"
         << "  \"invocation\": {\n"
         << "    \"argv\": [" << render_argv(bundle.argv) << "],\n"
         << "    \"argv_hex\": [" << render_argv_hex(bundle.argv) << "]\n"
         << "  },\n"
         << "  \"normalized_config\": " << normalized_config << ",\n"
         << "  \"normalized_config_path\": " << json_string(bundle.config_path) << ",\n"
          << "  \"normalized_config_sha256\": "
         << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null") << ",\n"
         << "  \"normalized_config_checksum_status\": "
          << json_string(bundle.config_checksum_status) << ",\n"
         << "  \"source_commit\": "
         << (build_provenance::source_commit_known
                 ? json_string(build_provenance::source_commit)
                 : "null")
         << ",\n"
         << "  \"source_dirty\": " << build_provenance::source_dirty_json << ",\n"
         << "  \"source_capture_time_utc\": " << json_string(build_provenance::source_capture_time_utc) << ",\n"
         << "  \"source_capture_method\": \"CMake configure/build-time git observation; not a runtime-tree observation\",\n"
         << "  \"os\": " << json_string(bundle.os) << ",\n"
         << "  \"kernel\": " << json_string(bundle.kernel) << ",\n"
         << "  \"toolchain\": " << json_string(std::string{build_provenance::compiler_id} + " " + build_provenance::compiler_version) << ",\n"
         << "  \"build\": " << json_string(std::string{"C++17; "} + build_provenance::cmake_generator + "; " + build_provenance::build_type) << ",\n"
         << "  \"seed\": " << options.seed << ",\n"
         << "  \"repetition\": " << options.repetitions << ",\n"
         << "  \"clock_source\": \"CLOCK_MONOTONIC\",\n"
         << "  \"worker_cpu_clock_source\": \"CLOCK_THREAD_CPUTIME_ID\",\n"
         << "  \"clock_resolution_ns\": " << bundle.clock_resolution_ns << ",\n"
         << "  \"clock_uncertainty_ns\": null,\n"
         << "  \"power_mode\": \"UNKNOWN\",\n"
         << "  \"thermal_summary\": \"UNKNOWN\",\n"
         << "  \"forecast_cache_counters\": ";
  if (completion.execution &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& counts = completion.execution->forecast_cache_counts;
    output << "{\"hits\": " << counts.forecast_cache_hits
           << ", \"misses\": " << counts.forecast_cache_misses
           << ", \"fallbacks\": " << counts.forecast_cache_fallbacks
           << ", \"invalidations\": " << counts.forecast_cache_invalidations
           << ", \"clock_regressions\": " << counts.forecast_cache_clock_regressions << "}";
  } else output << "null";
  output << ",\n  \"static_periodic_metadata_counters\": ";
  if (completion.execution &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& counts = completion.execution->forecast_cache_counts;
    output << "{\"builds\": " << counts.static_metadata_builds
           << ", \"queries\": " << counts.static_metadata_queries
           << ", \"fallbacks\": " << counts.static_metadata_fallbacks << "}";
  } else output << "null";
  output << ",\n  \"incremental_periodic_index_counters\": ";
  if (completion.execution &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& counts = completion.execution->forecast_cache_counts;
    output << "{\"builds\": " << counts.incremental_index_builds
           << ", \"queries\": " << counts.incremental_index_queries
           << ", \"removals\": " << counts.incremental_index_removals
           << ", \"fallbacks\": " << counts.incremental_index_fallbacks
           << ", \"regressions\": " << counts.incremental_index_regressions << "}";
  } else output << "null";
  output << ",\n  \"optional_metadata_setup_counters\": ";
  if (completion.execution &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& counts = completion.execution->forecast_cache_counts;
    output << "{\"static_values_prepared\": " << counts.static_metadata_values_prepared
           << ", \"incremental_nodes_prepared\": " << counts.incremental_index_nodes_prepared
           << ", \"allocation_failures\": " << counts.optional_metadata_allocation_failures << "}";
  } else output << "null";
  output << ",\n  \"pcas_acceleration_exceptions\": ";
  if (completion.execution &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& counts = completion.execution->forecast_cache_counts;
    output << "{\"transitions\": " << counts.acceleration_exception_transitions
           << ", \"jitter\": " << counts.acceleration_exception_jitter
           << ", \"overrun\": " << counts.acceleration_exception_overrun
           << ", \"metadata\": " << counts.acceleration_exception_metadata
           << ", \"mismatch\": " << counts.acceleration_exception_mismatch
           << ", \"unobserved\": " << counts.acceleration_exception_unobserved
           << ", \"reference_queries\": " << counts.acceleration_exception_reference_queries << "}";
  } else output << "null";
  if (options.mts_eq_level || options.mts_eq_dual_observation) {
    output << ",\n  \"mts_eq_counters\": ";
    if (completion.execution &&
        completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
      const auto& counts = completion.execution->forecast_cache_counts;
      output << "{\"recoveries\": " << counts.mts_eq_recoveries
             << ", \"boundary_hits\": " << counts.mts_eq_boundary_hits << "}";
    } else output << "null";
    output << ",\n  \"mts_eq_fast_boundary_hits\": ";
    if (completion.execution &&
        completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
      output << completion.execution->forecast_cache_counts.mts_eq_fast_boundary_hits;
    } else output << "null";
    output << ",\n  \"mts_eq_temporal\": ";
    if (completion.execution &&
        completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
      const auto& counts = completion.execution->forecast_cache_counts;
      output << "{\"builds\": " << counts.mts_eq_temporal_builds
             << ", \"uses\": " << counts.mts_eq_temporal_uses
             << ", \"reuse_hits\": " << counts.mts_eq_temporal_reuse_hits
             << ", \"invalidations\": " << counts.mts_eq_temporal_invalidations
             << ", \"commit_checks\": " << counts.mts_eq_temporal_commit_checks
             << ", \"commit_reuses\": " << counts.mts_eq_temporal_commit_reuses
             << ", \"commit_fallbacks\": " << counts.mts_eq_temporal_commit_fallbacks << "}";
    } else output << "null";
  }
  output << ",\n  \"pcas_work_diagnostics\": ";
  if (options.pcas_work_diagnostics && completion.execution &&
      completion.status == "PASS" && completion.exit_code &&
      *completion.exit_code == 0 && completion.execution->exit_code == 0 &&
      completion.execution->trace_collection_status == TraceCollectionStatus::Complete) {
    const auto& execution = *completion.execution;
    output << "{\"schema\": \"pcas.work.v1\", \"scope\": \"retained_pcas_dispatch_events\", "
           << "\"dispatch_events_dropped\": " << execution.dispatch_event_loss_count
           << ", \"dispatch_clock_unavailable\": " << execution.dispatch_clock_unavailable_count
           << ", \"records\": [";
    for (std::size_t index = 0; index < execution.pcas_work_records.size(); ++index) {
      const auto& record = execution.pcas_work_records[index];
      const auto& work = record.work;
      if (index) output << ',';
      output << "{\"run_id\": " << json_string(record.run_id)
             << ", \"event_sequence\": " << record.event_sequence
             << ", \"forecast_visits\": " << work.forecast_visits
             << ", \"forecast_charged\": " << work.forecast_charged
             << ", \"alternative_attempts\": " << work.alternative_attempts
             << ", \"baseline_entries\": " << work.baseline_entries
             << ", \"baseline_completions\": " << work.baseline_completions
             << ", \"baseline_aborted\": " << work.baseline_entries - work.baseline_completions
             << ", \"alternative_entries\": " << work.alternative_entries
             << ", \"alternative_completions\": " << work.alternative_completions
             << ", \"alternative_aborted\": " << work.alternative_entries - work.alternative_completions
             << ", \"wait_entries\": " << work.wait_entries
             << ", \"wait_completions\": " << work.wait_completions
             << ", \"wait_aborted\": " << work.wait_entries - work.wait_completions << '}';
    }
    output << "]}";
  } else output << "null";
  output << ",\n  \"trace_event_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->trace_event_count;
  } else output << "null";
  output << ",\n  \"trace_loss_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->trace_loss_count;
  } else output << "null";
  output << ",\n  \"dispatch_event_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->dispatch_event_count;
  } else output << "null";
  output << ",\n  \"dispatch_event_loss_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->dispatch_event_loss_count;
  } else output << "null";
  output << ",\n  \"dispatch_selected_event_count\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->dispatch_selected_event_count;
  } else output << "null";
  output << ",\n  \"dispatch_wait_event_count\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->dispatch_wait_event_count;
  } else output << "null";
  output << ",\n  \"dispatch_wait_duration_ns\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->dispatch_wait_duration_ns;
  } else output << "null";
  output << ",\n  \"dispatch_clock_unavailable_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->dispatch_clock_unavailable_count;
  } else output << "null";
  output << ",\n  \"no_ready_idle_event_count\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->no_ready_idle_event_count;
  } else output << "null";
  output << ",\n  \"no_ready_idle_duration_ns\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->no_ready_idle_duration_ns;
  } else output << "null";
  output << ",\n  \"no_ready_idle_event_loss_count\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->no_ready_idle_event_loss_count;
  } else output << "null";
  output << ",\n  \"no_ready_idle_clock_unavailable_count\": ";
  if (completion.execution != nullptr && options.tracing_enabled) {
    output << completion.execution->no_ready_idle_clock_unavailable_count;
  } else output << "null";
  output << ",\n  \"active_window_count\": ";
  if (completion.execution != nullptr) output << completion.execution->active_window_count;
  else output << "null";
  output << ",\n  \"active_first_window_start_ns\": ";
  if (completion.execution != nullptr && completion.execution->active_first_window_start_ns) {
    output << *completion.execution->active_first_window_start_ns;
  } else output << "null";
  output << ",\n  \"active_last_window_end_ns\": ";
  if (completion.execution != nullptr && completion.execution->active_last_window_end_ns) {
    output << *completion.execution->active_last_window_end_ns;
  } else output << "null";
  output << ",\n  \"active_wall_ns\": ";
  if (completion.execution != nullptr) output << completion.execution->active_wall_ns;
  else output << "null";
  output << ",\n  \"active_wall_known_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->active_wall_known_count;
  } else output << "null";
  output << ",\n  \"active_start_bracket_ns\": ";
  if (completion.execution != nullptr && completion.execution->active_bracket_known_count ==
          completion.execution->active_window_count) {
    output << completion.execution->active_start_bracket_ns;
  } else output << "null";
  output << ",\n  \"active_end_bracket_ns\": ";
  if (completion.execution != nullptr && completion.execution->active_bracket_known_count ==
          completion.execution->active_window_count) {
    output << completion.execution->active_end_bracket_ns;
  } else output << "null";
  output << ",\n  \"active_total_bracket_skew_ns\": ";
  if (completion.execution != nullptr && completion.execution->active_bracket_known_count ==
          completion.execution->active_window_count) {
    output << completion.execution->active_total_bracket_skew_ns;
  } else output << "null";
  output << ",\n  \"active_bracket_known_count\": ";
  if (completion.execution != nullptr) output << completion.execution->active_bracket_known_count;
  else output << "null";
  output << ",\n  \"active_process_cpu_ns\": ";
  if (completion.execution != nullptr &&
      completion.execution->active_process_cpu_known_count ==
          completion.execution->active_window_count) {
    output << completion.execution->active_process_cpu_ns;
  } else output << "null";
  output << ",\n  \"active_process_cpu_known_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->active_process_cpu_known_count;
  } else output << "null";
  output << ",\n  \"active_process_cpu_clock_unavailable_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->active_process_cpu_clock_unavailable_count;
  } else output << "null";
  output << ",\n  \"active_process_cpu_utilization\": ";
  if (completion.execution != nullptr && completion.execution->active_wall_ns > 0 &&
      completion.execution->active_wall_known_count ==
          completion.execution->active_window_count &&
      completion.execution->active_process_cpu_known_count ==
          completion.execution->active_window_count) {
    output << static_cast<double>(completion.execution->active_process_cpu_ns) /
                 static_cast<double>(completion.execution->active_wall_ns);
  } else output << "null";
  output << ",\n  \"active_window_boundaries\": \"outer CLOCK_MONOTONIC bracket immediately before start CPU endpoint through immediately after end CPU endpoint; CPU and wall calls are not simultaneous\",\n"
             "  \"active_scope\": \"all threads in this process after release_workers and through successful wait_idle; excludes stop and serialization\",\n"
             "  \"active_endpoint_skew\": \"start and end monotonic bracket widths and their checked sum are reported in ns\",\n"
             "  \"active_process_cpu_clock\": \"CLOCK_PROCESS_CPUTIME_ID; null on endpoint failure\",\n"
             "  \"whole_process_rusage_semantics\": \"unchanged external RUSAGE_CHILDREN runner interval\"";
  output << ",\n  \"trace_collection_status\": " << json_string(trace_status) << ",\n"
         << "  \"observed_queue_depth_high_water\": ";
  if (completion.execution != nullptr &&
      completion.execution->observed_queue_depth_high_water) {
    output << *completion.execution->observed_queue_depth_high_water;
  } else output << "null";
  output << ",\n  \"telemetry_status\": "
          << json_string(completion.execution != nullptr
                            ? completion.execution->telemetry_status
                            : "NOT_STARTED")
          << ",\n  \"result_freshness_valid_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->result_fresh_valid_count;
  } else output << "null";
  output << ",\n  \"result_freshness_stale_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->result_fresh_stale_count;
  } else output << "null";
  output << ",\n  \"result_freshness_unknown_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->result_fresh_unknown_count;
  } else output << "null";
  output << ",\n  \"result_freshness_known_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->result_fresh_valid_count +
                  completion.execution->result_fresh_stale_count;
  } else output << "null";
  output << ",\n  \"result_freshness_evaluated_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->result_fresh_valid_count +
                  completion.execution->result_fresh_stale_count +
                  completion.execution->result_fresh_unknown_count;
  } else output << "null";
  output << ",\n  \"result_freshness_known_coverage\": ";
  if (completion.execution != nullptr &&
      options.result_freshness_limit_ns.has_value() &&
      completion.execution->offered_count > 0) {
    output << static_cast<double>(
                  completion.execution->result_fresh_valid_count +
                  completion.execution->result_fresh_stale_count) /
                  static_cast<double>(completion.execution->offered_count);
  } else output << "null";
  output << ",\n  \"offered_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->offered_count;
  } else output << "null";
  output << ",\n  \"terminal_conservation_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->terminal_conservation_count;
  } else output << "null";
  output << ",\n  \"result_freshness_metric_status\": "
         << json_string(options.result_freshness_limit_ns.has_value()
                            ? "CONFIGURED"
                            : "NOT_CONFIGURED");
  output << ",\n  \"result_freshness_violation_rate\": ";
  if (completion.execution != nullptr &&
      completion.execution->result_fresh_valid_count +
              completion.execution->result_fresh_stale_count >
          0) {
    output << static_cast<double>(completion.execution->result_fresh_stale_count) /
                  static_cast<double>(
                      completion.execution->result_fresh_valid_count +
                      completion.execution->result_fresh_stale_count);
  } else output << "null";
  output << ",\n  \"source_generated_event_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->source_generated_event_count;
  } else output << "null";
  output << ",\n  \"source_missed_event_count\": ";
  if (completion.execution != nullptr) {
    output << completion.execution->source_missed_event_count;
  } else output << "null";
  output << ",\n"
         << "  \"result_delivery_semantics\": \"synchronous handler return; no independent delivery event\",\n"
         << "  \"outputs\": {\n"
         << "    \"bundle_path\": " << json_string(bundle.directory_path) << ",\n"
         << "    \"manifest_path\": " << json_string(bundle.manifest_path) << ",\n"
         << "    \"config\": {\"path\": " << json_string(bundle.config_path)
         << ", \"sha256\": " << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null")
         << ", \"checksum_status\": " << json_string(bundle.config_checksum_status) << "},\n"
         << "    \"result\": {\"path\": " << json_string(bundle.result_path)
         << ", \"sha256\": " << (completion.result_hash ? json_string(*completion.result_hash) : "null")
         << ", \"checksum_status\": " << json_string(completion.result_hash_status) << "},\n"
          << "    \"dispatch_result\": {\"path\": "
         << json_string(bundle.dispatch_result_path)
         << ", \"sha256\": "
         << (completion.dispatch_result_hash
                 ? json_string(*completion.dispatch_result_hash) : "null")
         << ", \"checksum_status\": "
          << json_string(completion.dispatch_result_hash_status) << "},\n"
          << "    \"pcas_dispatch_result\": {\"path\": "
          << json_string(bundle.pcas_dispatch_result_path)
           << ", \"schema\": \"decisions.pcas.v2\", \"sha256\": "
          << (completion.pcas_dispatch_result_hash
                  ? json_string(*completion.pcas_dispatch_result_hash) : "null")
          << ", \"checksum_status\": "
          << json_string(completion.pcas_dispatch_result_hash_status) << "},\n"
         << "    \"source_samples\": {\"path\": "
         << json_string(bundle.source_samples_path)
         << ", \"sha256\": "
         << (completion.source_samples_hash
                 ? json_string(*completion.source_samples_hash) : "null")
         << ", \"checksum_status\": "
         << json_string(completion.source_samples_hash_status) << "},\n"
         << "    \"requested_csv_path\": " << optional_json_string(options.csv_output_path) << ",\n"
         << "    \"requested_csv_sha256\": " << (completion.external_hash ? json_string(*completion.external_hash) : "null") << ",\n"
         << "    \"requested_csv_checksum_status\": " << json_string(completion.external_hash_status) << "\n"
         << "  },\n  \"artifacts\": [\n"
         << "    {\"path\": " << json_string(bundle.config_path)
         << ", \"sha256\": " << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null")
         << ", \"checksum_status\": " << json_string(bundle.config_checksum_status) << "},\n"
         << "    {\"path\": " << json_string(bundle.result_path)
         << ", \"sha256\": " << (completion.result_hash ? json_string(*completion.result_hash) : "null")
         << ", \"checksum_status\": " << json_string(completion.result_hash_status) << "},\n"
          << "    {\"path\": " << json_string(bundle.dispatch_result_path)
         << ", \"sha256\": "
         << (completion.dispatch_result_hash
                 ? json_string(*completion.dispatch_result_hash) : "null")
         << ", \"checksum_status\": "
          << json_string(completion.dispatch_result_hash_status) << "},\n"
          << "    {\"path\": " << json_string(bundle.pcas_dispatch_result_path)
           << ", \"schema\": \"decisions.pcas.v2\", \"sha256\": "
          << (completion.pcas_dispatch_result_hash
                  ? json_string(*completion.pcas_dispatch_result_hash) : "null")
          << ", \"checksum_status\": "
          << json_string(completion.pcas_dispatch_result_hash_status) << "},\n"
         << "    {\"path\": " << json_string(bundle.source_samples_path)
         << ", \"sha256\": "
         << (completion.source_samples_hash
                 ? json_string(*completion.source_samples_hash) : "null")
         << ", \"checksum_status\": "
         << json_string(completion.source_samples_hash_status) << "}\n"
         << "  ],\n  \"failure\": "
         << (completion.failure.empty() ? "null" : json_string(completion.failure)) << ",\n"
         << "  \"limitations\": [\n"
         << "    \"Synthetic CPU-loop work is not calibrated application work or hard-real-time evidence\",\n"
           << "    \"Configured clock-offset uncertainty is an input, not an observed clock measurement; power mode and thermal state are UNKNOWN\",\n"
           << "    \"Only same-domain result freshness is implemented; cross-domain conversion and canonical standalone freshness-check linkage remain unavailable\",\n"
          << "    \"Freshness UNKNOWN rows are excluded from the valid-plus-stale violation-rate denominator and retained in a separate count\",\n"
         << "    \"Source commit and dirty state describe the repository observed when this binary was built, not when it was run; unavailable Git observations are null\",\n"
         << "    \"Handler return is both work completion and result delivery; no independent delivery event exists\",\n"
          << "    \"Queue high-water is the maximum retained trace snapshot; TRACE_DISABLED or TRACE_LOSS means it is unavailable or a lower bound, not a complete runtime maximum\",\n"
           << "    \"Fixed-guard uses no cost estimate; release-edf and cost-slack use configured estimates that are not measured execution costs\",\n"
            << "    \"Release-aware and PCAS decisions provide no individual feasibility or hard-real-time guarantee; estimated costs are configured estimates, not WCET\",\n"
            << "    \"PCAS has no chain metadata in this runtime; it uses only bounded forecast counterfactuals and falls back explicitly when inputs are unavailable\",\n"
            << "    \"PCAS forecast confidence and observation age are optional explicit metadata; missing or stale metadata is UNKNOWN and never inferred from scheduled release timestamps\",\n"
           << "    \"NO_READY_IDLE measures only the empty-queue condition-variable wait through mutex reacquisition; it excludes handler execution and is separate from policy WAIT/defer\",\n"
         << "    \"manifest.json is excluded from artifact hashing because it contains artifact digest fields\"\n"
         << "  ]\n}\n";
  return output.str();
}

}
