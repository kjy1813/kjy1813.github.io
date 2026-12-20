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
            << "\nresponse_sample_count=" << responses.size();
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
            << "\ncompleted_jobs_per_second="
            << static_cast<double>(counts.completed_on_time + counts.late) /
                   measured_seconds
            << "\ntrace_mode=" << (tracing_enabled ? "on" : "off")
            << "\nscheduled_start_lead_ns=" << scheduled_start_lead_ns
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
