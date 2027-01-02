#include "runtime_baseline_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <ostream>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

std::uint64_t percentile(const std::vector<std::uint64_t>& sorted_values,
                         const std::size_t percentage) {
  const auto index = (sorted_values.size() - 1) * percentage / 100;
  return sorted_values[index];
}

const char* outcome_label(const DispatchTelemetryOutcome outcome) {
  switch (outcome) {
    case DispatchTelemetryOutcome::Selected: return "SELECTED";
    case DispatchTelemetryOutcome::Wait: return "WAIT";
    case DispatchTelemetryOutcome::NoReadyIdle: return "NO_READY_IDLE";
  }
  return "INVALID";
}

const char* wake_reason_label(const DispatchWakeReason reason) {
  switch (reason) {
    case DispatchWakeReason::NotApplicable: return "NOT_APPLICABLE";
    case DispatchWakeReason::RequestedDeadline: return "REQUESTED_DEADLINE";
    case DispatchWakeReason::NotifiedOrSpurious: return "NOTIFIED_OR_SPURIOUS";
    case DispatchWakeReason::Admission: return "ADMISSION";
    case DispatchWakeReason::Stopping: return "STOPPING";
    case DispatchWakeReason::ClockUnavailable: return "CLOCK_UNAVAILABLE";
  }
  return "INVALID";
}

const char* pcas_action_label(const PcasAction action) {
  switch (action) {
    case PcasAction::NotApplicable: return "NOT_APPLICABLE";
    case PcasAction::EdfFastPath: return "EDF_FAST_PATH";
    case PcasAction::Alternative: return "ALTERNATIVE";
    case PcasAction::Wait: return "WAIT";
    case PcasAction::FallbackEdf: return "FALLBACK_EDF";
    case PcasAction::ForcedDefer: return "FORCED_DEFER";
    case PcasAction::WaitSuppressed: return "WAIT_SUPPRESSED";
  }
  return "INVALID";
}

const char* pcas_reason_label(const PcasFallbackReason reason) {
  switch (reason) {
    case PcasFallbackReason::None: return "NONE";
    case PcasFallbackReason::MissingForecast: return "MISSING_FORECAST";
    case PcasFallbackReason::LowConfidenceCost: return "LOW_CONFIDENCE_COST";
    case PcasFallbackReason::ForecastStale: return "FORECAST_STALE";
    case PcasFallbackReason::BudgetExhausted: return "BUDGET_EXHAUSTED";
    case PcasFallbackReason::ConstraintUncertain: return "CONSTRAINT_UNCERTAIN";
    case PcasFallbackReason::ForecastUncertain: return "FORECAST_UNCERTAIN";
    case PcasFallbackReason::CounterfactualDisabled: return "COUNTERFACTUAL_DISABLED";
    case PcasFallbackReason::RiskGateDisabled: return "RISK_GATE_DISABLED";
    case PcasFallbackReason::AlternativeDisabled: return "ALTERNATIVE_DISABLED";
    case PcasFallbackReason::WaitDisabled: return "WAIT_DISABLED";
  }
  return "INVALID";
}

const char* comparison_label(const ClockComparisonStatus status) {
  switch (status) {
    case ClockComparisonStatus::SameDomain: return "SAME_DOMAIN";
    case ClockComparisonStatus::Incomparable: return "INCOMPARABLE";
  }
  return "INVALID";
}

const char* freshness_outcome_label(const FreshnessOutcome outcome) {
  switch (outcome) {
    case FreshnessOutcome::Valid: return "VALID";
    case FreshnessOutcome::Stale: return "STALE";
    case FreshnessOutcome::Unknown: return "UNKNOWN";
  }
  return "INVALID";
}

const char* freshness_reason_label(const FreshnessUnknownReason reason) {
  switch (reason) {
    case FreshnessUnknownReason::ClockDomainIncomparable:
      return "CLOCK_DOMAIN_INCOMPARABLE";
    case FreshnessUnknownReason::SourceTimeAfterCheck:
      return "SOURCE_TIME_AFTER_CHECK";
    case FreshnessUnknownReason::ClockUncertaintyInsufficient:
      return "CLOCK_UNCERTAINTY_INSUFFICIENT";
  }
  return "INVALID";
}

const char* source_event_status_label(const SourceEventStatus status) {
  switch (status) {
    case SourceEventStatus::Generated: return "GENERATED";
    case SourceEventStatus::Missed: return "MISSED";
  }
  return "INVALID";
}

}

bool write_csv_records(const RunSummary& summary, std::ostream& csv_output) {
  for (const auto& record : summary.records) {
    csv_output << summary.run_id << ',' << record.release.id.task_id << ','
               << record.release.id.sequence << ',' << record.priority << ','
               << record.work_iterations << ',' << record.release.release_ns << ','
               << record.actual_release_ns << ','
               << record.actual_release_ns - record.release.release_ns << ',';
    if (record.enqueue_ns) csv_output << *record.enqueue_ns;
    csv_output << ',';
    if (record.dequeue_ns) csv_output << *record.dequeue_ns;
    csv_output << ',';
    if (record.worker_start_ns) csv_output << *record.worker_start_ns;
    csv_output << ',' << record.release.deadline_ns << ',';
    if (record.completion_ns.has_value()) csv_output << *record.completion_ns;
    csv_output << ',';
    if (record.result_delivery_ns) csv_output << *record.result_delivery_ns;
    csv_output << ',';
    if (record.terminal_ns) csv_output << *record.terminal_ns;
    csv_output << ',';
    if (record.response_ns.has_value()) csv_output << *record.response_ns;
    csv_output << ',';
    if (record.actual_response_ns.has_value()) csv_output << *record.actual_response_ns;
    csv_output << ',';
    if (record.work_start_ns.has_value() && record.completion_ns.has_value()) {
      csv_output << *record.completion_ns - *record.work_start_ns;
    }
    csv_output << ',';
    if (record.worker_wall_interval_ns) csv_output << *record.worker_wall_interval_ns;
    csv_output << ',';
    if (record.worker_thread_cpu_interval_ns) {
      csv_output << *record.worker_thread_cpu_interval_ns;
    }
    csv_output << ',';
    if (record.worker_index) csv_output << *record.worker_index;
    csv_output << ',' << record.stage_status
               << ",synchronous_handler_return," << record.terminal_status << ','
               << record.checksum << ',';
    if (record.trace_terminal_ns) csv_output << *record.trace_terminal_ns;
    csv_output << ',';
    if (record.enqueue_event_sequence) csv_output << *record.enqueue_event_sequence;
    csv_output << ',';
    if (record.dequeue_event_sequence) csv_output << *record.dequeue_event_sequence;
    csv_output << ',';
    if (record.worker_start_event_sequence) {
      csv_output << *record.worker_start_event_sequence;
    }
    csv_output << ',';
    if (record.terminal_event_sequence) csv_output << *record.terminal_event_sequence;
    csv_output << ',';
    if (record.enqueue_order) csv_output << *record.enqueue_order;
    csv_output << ',';
    if (record.enqueue_queue_depth) csv_output << *record.enqueue_queue_depth;
    csv_output << ',';
    if (record.dequeue_queue_depth) csv_output << *record.dequeue_queue_depth;
    csv_output << ',';
    if (record.worker_start_queue_depth) csv_output << *record.worker_start_queue_depth;
    csv_output << ',';
    if (record.terminal_queue_depth) csv_output << *record.terminal_queue_depth;
    csv_output << ',';
    if (record.enqueue_active_workers) csv_output << *record.enqueue_active_workers;
    csv_output << ',';
    if (record.dequeue_active_workers) csv_output << *record.dequeue_active_workers;
    csv_output << ',';
    if (record.worker_start_active_workers) {
      csv_output << *record.worker_start_active_workers;
    }
    csv_output << ',';
    if (record.terminal_active_workers) csv_output << *record.terminal_active_workers;
    csv_output << ',';
    if (summary.observed_queue_depth_high_water) {
      csv_output << *summary.observed_queue_depth_high_water;
    }
    csv_output << ',' << summary.telemetry_status << ',';
    if (record.decision_started_ns) csv_output << *record.decision_started_ns;
    csv_output << ',';
    if (record.decision_completed_ns) csv_output << *record.decision_completed_ns;
    csv_output << ',';
    if (record.decision_duration_ns) csv_output << *record.decision_duration_ns;
    csv_output << ',';
    if (record.result_freshness) {
      csv_output << record.result_freshness->source.source_id << ','
                 << record.result_freshness->source.signal_id << ','
                 << record.result_freshness->source.sequence << ','
                 << record.result_freshness->source.source_timestamp_ns << ','
                 << record.result_freshness->source.source_clock_domain_id << ','
                 << record.result_freshness->freshness_limit_ns;
    } else {
      csv_output << ",,,,,";
    }
    csv_output << ',';
    if (record.result_freshness_check) {
      const auto& check = *record.result_freshness_check;
      csv_output << check.check_timestamp_ns << ','
                 << check.check_clock_domain_id << ','
                 << comparison_label(check.clock_comparison_status) << ',';
      if (check.clock_offset_uncertainty_ns) {
        csv_output << *check.clock_offset_uncertainty_ns;
      }
      csv_output << ',';
      if (check.freshness_uncertainty_limit_ns) {
        csv_output << *check.freshness_uncertainty_limit_ns;
      }
      csv_output << ',';
      if (check.age_ns) csv_output << *check.age_ns;
      csv_output << ',' << freshness_outcome_label(check.outcome) << ',';
      if (check.unknown_reason) {
        csv_output << freshness_reason_label(*check.unknown_reason);
      }
    } else {
      csv_output << ",,,,,,"
                 << (record.result_freshness ? "NOT_EVALUATED"
                                             : "NOT_CONFIGURED")
                 << ',';
    }
    csv_output << '\n';
    if (!csv_output) return false;
  }
  return true;
}

bool write_dispatch_records(const RunSummary& summary,
                            std::ostream& dispatch_output) {
  for (const auto& event : summary.dispatch_events) {
    dispatch_output << summary.run_id << ',' << event.event_sequence << ','
                    << event.worker_index << ',' << outcome_label(event.outcome)
                    << ',';
    if (event.selected_id) dispatch_output << event.selected_id->task_id;
    dispatch_output << ',';
    if (event.selected_id) dispatch_output << event.selected_id->sequence;
    dispatch_output << ',';
    if (event.selected_enqueue_order) {
      dispatch_output << *event.selected_enqueue_order;
    }
    dispatch_output << ',';
    if (event.decision_started_ns) dispatch_output << *event.decision_started_ns;
    dispatch_output << ',';
    if (event.decision_completed_ns) dispatch_output << *event.decision_completed_ns;
    dispatch_output << ',';
    if (event.decision_started_ns && event.decision_completed_ns) {
      dispatch_output << *event.decision_completed_ns - *event.decision_started_ns;
    }
    dispatch_output << ',';
    if (event.requested_wake_ns) dispatch_output << *event.requested_wake_ns;
    dispatch_output << ',';
    if (event.actual_resume_ns) dispatch_output << *event.actual_resume_ns;
    dispatch_output << ',';
    if (event.outcome == DispatchTelemetryOutcome::Wait &&
        event.actual_resume_ns && event.decision_completed_ns) {
      dispatch_output << *event.actual_resume_ns - *event.decision_completed_ns;
    }
    dispatch_output << ',' << wake_reason_label(event.wake_reason) << ',';
    if (event.idle_started_ns) dispatch_output << *event.idle_started_ns;
    dispatch_output << ',';
    if (event.outcome == DispatchTelemetryOutcome::NoReadyIdle &&
        event.idle_started_ns && event.actual_resume_ns) {
      dispatch_output << *event.actual_resume_ns - *event.idle_started_ns;
    }
     dispatch_output << ','
                     << (event.wake_reason == DispatchWakeReason::ClockUnavailable
                             ? "CLOCK_UNAVAILABLE" : "COMPLETE")
                     << '\n';
    if (!dispatch_output) return false;
  }
  return true;
}

bool write_pcas_dispatch_records(const RunSummary& summary,
                                 std::ostream& dispatch_output) {
  for (const auto& event : summary.dispatch_events) {
    dispatch_output << summary.run_id << ',' << event.event_sequence << ','
                    << event.worker_index << ',' << outcome_label(event.outcome)
                    << ',';
    if (event.selected_id) dispatch_output << event.selected_id->task_id;
    dispatch_output << ',';
    if (event.selected_id) dispatch_output << event.selected_id->sequence;
    dispatch_output << ',';
    if (event.selected_enqueue_order) dispatch_output << *event.selected_enqueue_order;
    dispatch_output << ',';
    if (event.decision_started_ns) dispatch_output << *event.decision_started_ns;
    dispatch_output << ',';
    if (event.decision_completed_ns) dispatch_output << *event.decision_completed_ns;
    dispatch_output << ',';
    if (event.decision_started_ns && event.decision_completed_ns) dispatch_output << *event.decision_completed_ns - *event.decision_started_ns;
    dispatch_output << ',';
    if (event.requested_wake_ns) dispatch_output << *event.requested_wake_ns;
    dispatch_output << ',';
    if (event.actual_resume_ns) dispatch_output << *event.actual_resume_ns;
    dispatch_output << ',';
    if (event.outcome == DispatchTelemetryOutcome::Wait && event.actual_resume_ns && event.decision_completed_ns) dispatch_output << *event.actual_resume_ns - *event.decision_completed_ns;
    dispatch_output << ',' << wake_reason_label(event.wake_reason) << ',';
    if (event.idle_started_ns) dispatch_output << *event.idle_started_ns;
    dispatch_output << ',';
    if (event.outcome == DispatchTelemetryOutcome::NoReadyIdle && event.idle_started_ns && event.actual_resume_ns) dispatch_output << *event.actual_resume_ns - *event.idle_started_ns;
    dispatch_output << ',' << (event.wake_reason == DispatchWakeReason::ClockUnavailable ? "CLOCK_UNAVAILABLE" : "COMPLETE")
                    << ',' << pcas_action_label(event.pcas_action)
                    << ',' << pcas_reason_label(event.pcas_fallback_reason)
                    << ',' << event.pcas_candidates_evaluated
                    << ',' << event.pcas_baseline_loss_ns
                    << ',' << event.pcas_selected_loss_ns << ',';
    if (event.pcas_execute_loss_ns) dispatch_output << *event.pcas_execute_loss_ns;
    dispatch_output << ',';
     if (event.pcas_alternative_loss_ns) dispatch_output << *event.pcas_alternative_loss_ns;
     dispatch_output << ',';
     if (event.pcas_wait_loss_ns) dispatch_output << *event.pcas_wait_loss_ns;
     dispatch_output << ',' << event.pcas_prediction_steps << ','
                     << event.pcas_prediction_step_budget;
     dispatch_output << '\n';
    if (!dispatch_output) return false;
  }
  return true;
}

bool write_source_records(const RunSummary& summary,
                          std::ostream& source_output) {
  for (const auto& event : summary.source_events) {
    source_output << summary.run_id << ',' << event.event_sequence << ','
                  << event.source_id << ',' << event.signal_id << ',';
    if (event.source_sequence) source_output << *event.source_sequence;
    source_output << ',' << event.scheduled_generation_ns << ','
                  << event.observation_timestamp_ns << ',';
    if (event.generation_timestamp_ns) {
      source_output << *event.generation_timestamp_ns;
    }
    source_output << ',';
    if (event.generation_lateness_ns) {
      source_output << *event.generation_lateness_ns;
    }
    source_output << ',' << source_event_status_label(event.status) << '\n';
    if (!source_output) return false;
  }
  return true;
}

void print_summary(const RunSummary& summary, const bool tracing_enabled) {
  std::vector<std::uint64_t> responses;
  std::vector<std::uint64_t> actual_responses;
  std::vector<std::uint64_t> handler_wall_durations;
  std::vector<std::uint64_t> worker_thread_cpu_durations;
  std::vector<std::uint64_t> release_lateness;
  std::vector<std::uint64_t> decision_durations;
  responses.reserve(summary.records.size());
  actual_responses.reserve(summary.records.size());
  handler_wall_durations.reserve(summary.records.size());
  worker_thread_cpu_durations.reserve(summary.records.size());
  release_lateness.reserve(summary.records.size());
  decision_durations.reserve(summary.records.size());
  for (const auto& record : summary.records) {
    if (record.response_ns.has_value()) responses.push_back(*record.response_ns);
    if (record.actual_response_ns.has_value()) {
      actual_responses.push_back(*record.actual_response_ns);
    }
    if (record.work_start_ns.has_value() && record.completion_ns.has_value()) {
      handler_wall_durations.push_back(*record.completion_ns - *record.work_start_ns);
    }
    if (record.worker_thread_cpu_interval_ns) {
      worker_thread_cpu_durations.push_back(*record.worker_thread_cpu_interval_ns);
    }
    release_lateness.push_back(record.actual_release_ns - record.release.release_ns);
    if (record.decision_duration_ns) {
      decision_durations.push_back(*record.decision_duration_ns);
    }
  }
  if (!responses.empty()) std::sort(responses.begin(), responses.end());
  if (!actual_responses.empty()) std::sort(actual_responses.begin(), actual_responses.end());
  if (!handler_wall_durations.empty()) {
    std::sort(handler_wall_durations.begin(), handler_wall_durations.end());
  }
  if (!worker_thread_cpu_durations.empty()) {
    std::sort(worker_thread_cpu_durations.begin(), worker_thread_cpu_durations.end());
  }
  if (!release_lateness.empty()) std::sort(release_lateness.begin(), release_lateness.end());
  if (!decision_durations.empty()) {
    std::sort(decision_durations.begin(), decision_durations.end());
  }
  const auto& counts = summary.runtime_counts;
  const auto deadline_misses = counts.deadline_miss_count;
  const auto freshness_known =
      counts.result_fresh_valid + counts.result_fresh_stale;
  const auto freshness_evaluated =
      freshness_known + counts.result_fresh_unknown;
  const bool freshness_configured = std::any_of(
      summary.records.begin(), summary.records.end(),
      [](const auto& record) { return record.result_freshness.has_value(); });
  const auto measured_seconds =
      static_cast<double>(summary.measured_duration_ns) / 1'000'000'000.0;
  std::cerr << "evidence_class=MEASURED_SYNTHETIC_CPU_WORKLOAD\n"
            << "run_id=" << summary.run_id << "\noffered_count=" << summary.offered
            << "\nreleased_count=" << counts.released
            << "\ncompleted_on_time_count=" << counts.completed_on_time
            << "\nlate_count=" << counts.late
            << "\ndropped_count=" << counts.dropped
            << "\ndropped_queue_full_count=" << counts.queue_full
            << "\nexpired_before_work_count=" << counts.expired_before_work
            << "\nexpired_after_work_count=" << counts.expired_after_work
            << "\nunfinished_after_drain_count=" << counts.unfinished_after_drain
            << "\ncapacity_reached_count=" << counts.capacity_reached
            << "\nhandler_failure_count=" << counts.handler_failures
             << "\ndeadline_miss_count=" << deadline_misses
            << "\ndeadline_miss_rate="
            << static_cast<double>(deadline_misses) /
                   static_cast<double>(summary.offered)
             << "\nterminal_conservation_count="
             << counts.completed_on_time + counts.late + counts.dropped +
                    counts.expired_before_work + counts.expired_after_work +
                    counts.unfinished_after_drain
             << "\nresult_freshness_valid_count="
             << counts.result_fresh_valid
             << "\nresult_freshness_stale_count="
             << counts.result_fresh_stale
             << "\nresult_freshness_unknown_count="
             << counts.result_fresh_unknown
             << "\nresult_freshness_evaluated_count=" << freshness_evaluated
             << "\nresult_freshness_known_count=" << freshness_known
             << "\nresult_freshness_metric_status="
             << (freshness_configured ? "CONFIGURED" : "NOT_CONFIGURED")
             << "\nresult_freshness_known_coverage=";
  if (freshness_configured) {
    std::cerr << static_cast<double>(freshness_known) /
                     static_cast<double>(summary.offered);
  } else {
    std::cerr << "UNDEFINED";
  }
  std::cerr
             << "\nresult_freshness_violation_rate=";
  if (freshness_known == 0) {
    std::cerr << "UNDEFINED";
  } else {
    std::cerr << static_cast<double>(counts.result_fresh_stale) /
                     static_cast<double>(freshness_known);
  }
  std::cerr << "\nresponse_sample_count=" << responses.size();
  if (!responses.empty()) {
    std::cerr << "\nresponse_ns_p50=" << percentile(responses, 50)
              << "\nresponse_ns_p95=" << percentile(responses, 95)
              << "\nresponse_ns_p99=" << percentile(responses, 99)
              << "\nresponse_ns_max_observed=" << responses.back();
  }
  std::cerr << "\nactual_response_sample_count=" << actual_responses.size();
  if (!actual_responses.empty()) {
    std::cerr << "\nactual_response_ns_p50=" << percentile(actual_responses, 50)
              << "\nactual_response_ns_p95=" << percentile(actual_responses, 95)
              << "\nactual_response_ns_p99=" << percentile(actual_responses, 99)
              << "\nactual_response_ns_max_observed=" << actual_responses.back();
  }
  std::cerr << "\nhandler_wall_sample_count=" << handler_wall_durations.size();
  if (!handler_wall_durations.empty()) {
    std::cerr << "\nhandler_wall_ns_p50=" << percentile(handler_wall_durations, 50)
              << "\nhandler_wall_ns_p95=" << percentile(handler_wall_durations, 95)
              << "\nhandler_wall_ns_p99=" << percentile(handler_wall_durations, 99)
              << "\nhandler_wall_ns_max_observed=" << handler_wall_durations.back();
  }
  std::cerr << "\nworker_thread_cpu_sample_count="
            << worker_thread_cpu_durations.size();
  if (!worker_thread_cpu_durations.empty()) {
    std::cerr << "\nworker_thread_cpu_ns_p50="
              << percentile(worker_thread_cpu_durations, 50)
              << "\nworker_thread_cpu_ns_p95="
              << percentile(worker_thread_cpu_durations, 95)
              << "\nworker_thread_cpu_ns_p99="
              << percentile(worker_thread_cpu_durations, 99)
              << "\nworker_thread_cpu_ns_max_observed="
              << worker_thread_cpu_durations.back();
  }
  std::cerr << "\ndecision_duration_sample_count=" << decision_durations.size();
  if (!decision_durations.empty()) {
    std::cerr << "\ndecision_duration_ns_p50="
              << percentile(decision_durations, 50)
              << "\ndecision_duration_ns_p95="
              << percentile(decision_durations, 95)
              << "\ndecision_duration_ns_p99="
              << percentile(decision_durations, 99)
              << "\ndecision_duration_ns_max_observed="
              << decision_durations.back();
  }
  std::cerr << "\nrelease_lateness_ns_p50=" << percentile(release_lateness, 50)
            << "\nrelease_lateness_ns_p95=" << percentile(release_lateness, 95)
            << "\nrelease_lateness_ns_p99=" << percentile(release_lateness, 99)
            << "\nrelease_lateness_ns_max_observed=" << release_lateness.back()
             << "\nmeasured_duration_ns=" << summary.measured_duration_ns
             << "\nmeasured_duration_semantics=timeline_anchor_to_successful_wait_idle_observation"
             << "\nactive_window_start_ns=";
   if (summary.active_window_start_ns) std::cerr << *summary.active_window_start_ns;
   else std::cerr << "UNKNOWN";
   std::cerr << "\nactive_window_end_ns=";
   if (summary.active_window_end_ns) std::cerr << *summary.active_window_end_ns;
   else std::cerr << "UNKNOWN";
   std::cerr << "\nactive_wall_ns=";
   if (summary.active_wall_ns) std::cerr << *summary.active_wall_ns;
   else std::cerr << "UNKNOWN";
   std::cerr
             << "\nactive_window_semantics=outer_MONOTONIC_bracket_before_start_CPU_call_through_after_end_CPU_call"
             << "\nactive_scope=all_threads_in_this_process_from_after_release_workers_to_after_successful_wait_idle; excludes_stop_and_serialization"
             << "\nactive_clock_alignment=CPU_and_wall_endpoints_are_not_simultaneous; bracket_skew_is_reported"
             << "\nactive_start_bracket_ns=";
   if (summary.active_start_bracket_ns) std::cerr << *summary.active_start_bracket_ns;
   else std::cerr << "UNKNOWN";
   std::cerr << "\nactive_end_bracket_ns=";
   if (summary.active_end_bracket_ns) std::cerr << *summary.active_end_bracket_ns;
   else std::cerr << "UNKNOWN";
   std::cerr << "\nactive_total_bracket_skew_ns=";
   if (summary.active_total_bracket_skew_ns) {
     std::cerr << *summary.active_total_bracket_skew_ns;
   } else {
     std::cerr << "UNKNOWN";
   }
    std::cerr << "\nactive_process_cpu_clock=CLOCK_PROCESS_CPUTIME_ID"
              << "\nactive_process_cpu_ns=";
   if (summary.active_process_cpu_ns) std::cerr << *summary.active_process_cpu_ns;
   else std::cerr << "UNKNOWN";
   std::cerr << "\nactive_process_cpu_utilization=";
   if (summary.active_process_cpu_utilization) {
     std::cerr << *summary.active_process_cpu_utilization;
   } else {
     std::cerr << "UNKNOWN";
   }
   std::cerr
             << "\nwhole_process_rusage_semantics=unchanged_external_RUSAGE_CHILDREN_runner_interval"
       << "\nvalid_result_delivery_throughput_per_second="
             << static_cast<double>(counts.completed_on_time + counts.late) /
                    measured_seconds
             << "\nsource_generated_event_count="
             << std::count_if(summary.source_events.begin(),
                              summary.source_events.end(), [](const auto& event) {
                                return event.status == SourceEventStatus::Generated;
                              })
             << "\nsource_missed_event_count="
             << std::count_if(summary.source_events.begin(),
                              summary.source_events.end(), [](const auto& event) {
                                return event.status == SourceEventStatus::Missed;
                              })
            << "\ntrace_mode=" << (tracing_enabled ? "on" : "off")
      << "\nscheduled_start_lead_ns=" << scheduled_start_lead_ns
      << "\nscheduled_setup_guard_ns=" << scheduled_setup_guard_ns
             << "\ntrace_event_count=" << summary.trace_event_count
             << "\ntrace_loss_count=" << counts.trace_dropped
             << "\ndispatch_event_count="
             << std::count_if(summary.dispatch_events.begin(),
                              summary.dispatch_events.end(), [](const auto& event) {
                                return event.outcome !=
                                    DispatchTelemetryOutcome::NoReadyIdle;
                              })
             << "\nno_ready_idle_event_count="
             << std::count_if(summary.dispatch_events.begin(),
                              summary.dispatch_events.end(), [](const auto& event) {
                                return event.outcome ==
                                    DispatchTelemetryOutcome::NoReadyIdle;
                              })
             << "\ndispatch_event_loss_count="
             << counts.dispatch_telemetry_dropped
             << "\ndispatch_clock_unavailable_count="
             << counts.dispatch_clock_unavailable
             << "\nno_ready_idle_event_loss_count="
             << counts.no_ready_idle_telemetry_dropped
             << "\nno_ready_idle_clock_unavailable_count="
             << counts.no_ready_idle_clock_unavailable
             << "\nchecksum=" << summary.checksum
            << "\nlimitations=single-host virtual service; deterministic synthetic CPU loop; not calibrated application cost or hard-real-time evidence\n";
}

}
