#include "runtime_baseline_collection.hpp"

#include <set>
#include <tuple>
#include <utility>

namespace zonalsdv::sdv::baseline {
namespace {

std::string terminal_label(const zonalsdv::common::TerminalOutcome& outcome) {
  switch (outcome.status) {
    case zonalsdv::common::TerminalStatus::CompletedOnTime:
      return "COMPLETED_ON_TIME";
    case zonalsdv::common::TerminalStatus::Late:
      return "LATE";
    case zonalsdv::common::TerminalStatus::Dropped:
      if (outcome.reason == zonalsdv::common::TerminalReason::QueueFull) {
        return "DROPPED_QUEUE_FULL";
      }
      if (outcome.reason == zonalsdv::common::TerminalReason::HandlerFailed) {
        return "DROPPED_HANDLER_FAILED";
      }
      return "DROPPED";
    case zonalsdv::common::TerminalStatus::Expired:
      if (outcome.reason == zonalsdv::common::TerminalReason::TtlExpiredBeforeWork) {
        return "EXPIRED_BEFORE_WORK";
      }
      return "EXPIRED_AFTER_WORK";
    case zonalsdv::common::TerminalStatus::UnfinishedAfterDrain:
      return "UNFINISHED_AFTER_DRAIN";
  }
  return "INVALID_TERMINAL_STATUS";
}

bool terminal_stage(const TraceStage stage) {
  return stage == TraceStage::QueueFull || stage == TraceStage::CompletedOnTime ||
         stage == TraceStage::Late || stage == TraceStage::ExpiredBeforeWork ||
         stage == TraceStage::ExpiredAfterWork || stage == TraceStage::HandlerFailed;
}

bool attach_outcomes(RunCollection& collection) {
  if (collection.outcomes.size() != collection.records.size()) return false;
  std::set<std::tuple<std::string, std::string, std::uint64_t>> seen;
  for (const auto& outcome : collection.outcomes) {
    if (!seen.emplace(outcome.id.run_id, outcome.id.task_id,
                      outcome.id.sequence).second) {
      return false;
    }
    const auto found = collection.record_indexes.find(
        {outcome.id.task_id, outcome.id.sequence});
    if (found == collection.record_indexes.end()) return false;
    const auto index = found->second;
    if (index >= collection.records.size() ||
        !collection.records[index].has_value() ||
        collection.records[index]->release.id.run_id != outcome.id.run_id ||
        collection.records[index]->release.id.task_id != outcome.id.task_id ||
        collection.records[index]->release.id.sequence != outcome.id.sequence) {
      return false;
    }
    auto& record = *collection.records[index];
    if (outcome.terminal_ns < record.actual_release_ns ||
        (outcome.work_completion_ns.has_value() &&
         *outcome.work_completion_ns < record.actual_release_ns) ||
        (outcome.result_delivery_ns.has_value() &&
         *outcome.result_delivery_ns < record.actual_release_ns)) {
      return false;
    }
    record.completion_ns = outcome.work_completion_ns;
    record.result_delivery_ns = outcome.result_delivery_ns;
    record.terminal_ns = outcome.terminal_ns;
    record.terminal_status = terminal_label(outcome);
    if (outcome.result_delivery_ns.has_value()) {
      record.response_ns = *outcome.result_delivery_ns - record.release.release_ns;
      record.actual_response_ns =
          *outcome.result_delivery_ns - record.actual_release_ns;
    }
  }
  return true;
}

void attach_trace_event(CompletionRecord& record, const TraceEvent& event) {
  switch (event.stage) {
    case TraceStage::Enqueued:
      record.enqueue_ns = event.timestamp_ns;
      record.enqueue_event_sequence = event.event_sequence;
      record.enqueue_order = event.enqueue_order;
      record.enqueue_queue_depth = event.queue_depth;
      record.enqueue_active_workers = event.active_workers;
      break;
    case TraceStage::Dequeued:
      record.dequeue_ns = event.timestamp_ns;
      record.dequeue_event_sequence = event.event_sequence;
      record.dequeue_queue_depth = event.queue_depth;
      record.dequeue_active_workers = event.active_workers;
      break;
    case TraceStage::Started:
      record.worker_start_ns = event.timestamp_ns;
      record.worker_index = event.worker_index;
      record.worker_start_event_sequence = event.event_sequence;
      record.worker_start_queue_depth = event.queue_depth;
      record.worker_start_active_workers = event.active_workers;
      record.worker_thread_cpu_start_ns = event.thread_cpu_timestamp_ns;
      break;
    default:
      if (!terminal_stage(event.stage)) break;
      record.trace_terminal_ns = event.timestamp_ns;
      record.terminal_event_sequence = event.event_sequence;
      record.terminal_queue_depth = event.queue_depth;
      record.terminal_active_workers = event.active_workers;
      if (record.worker_start_ns && event.timestamp_ns >= *record.worker_start_ns) {
        record.worker_wall_interval_ns = event.timestamp_ns - *record.worker_start_ns;
      }
      if (record.worker_thread_cpu_start_ns && event.thread_cpu_timestamp_ns &&
          *event.thread_cpu_timestamp_ns >= *record.worker_thread_cpu_start_ns) {
        record.worker_thread_cpu_interval_ns =
            *event.thread_cpu_timestamp_ns - *record.worker_thread_cpu_start_ns;
      } else {
        record.worker_thread_cpu_interval_ns.reset();
      }
      break;
  }
}

bool attach_dispatch_events(RunCollection& collection) {
  for (const auto& event : collection.dispatch_events) {
    if (event.outcome == DispatchTelemetryOutcome::NoReadyIdle) {
      if (event.selected_id || event.selected_enqueue_order ||
          event.decision_started_ns || event.decision_completed_ns ||
          event.requested_wake_ns || !event.idle_started_ns ||
          (event.actual_resume_ns &&
           *event.actual_resume_ns < *event.idle_started_ns) ||
          (event.wake_reason != DispatchWakeReason::Admission &&
           event.wake_reason != DispatchWakeReason::Stopping &&
           event.wake_reason != DispatchWakeReason::ClockUnavailable) ||
          (!event.actual_resume_ns &&
           event.wake_reason != DispatchWakeReason::ClockUnavailable)) {
        return false;
      }
      continue;
    }
    if (!event.decision_started_ns || !event.decision_completed_ns ||
        *event.decision_completed_ns < *event.decision_started_ns ||
        event.idle_started_ns) {
      return false;
    }
    if (event.outcome == DispatchTelemetryOutcome::Wait) {
      if (event.selected_id || event.selected_enqueue_order ||
          !event.requested_wake_ns) return false;
      if (event.actual_resume_ns &&
          *event.actual_resume_ns < *event.decision_completed_ns) return false;
      continue;
    }
    if (!event.selected_id || !event.selected_enqueue_order ||
        event.requested_wake_ns || event.actual_resume_ns ||
        event.wake_reason != DispatchWakeReason::NotApplicable) return false;
    const auto found = collection.record_indexes.find(
        {event.selected_id->task_id, event.selected_id->sequence});
    if (found == collection.record_indexes.end() ||
        !collection.records[found->second] ||
        collection.records[found->second]->release.id.run_id !=
            event.selected_id->run_id) return false;
    auto& record = *collection.records[found->second];
    if (record.decision_started_ns) return false;
    record.decision_started_ns = *event.decision_started_ns;
    record.decision_completed_ns = *event.decision_completed_ns;
    record.decision_duration_ns =
        *event.decision_completed_ns - *event.decision_started_ns;
  }
  return true;
}

bool attach_trace(RunCollection& collection) {
  for (const auto& event : collection.trace) {
    const auto found = collection.record_indexes.find(
        {event.id.task_id, event.id.sequence});
    if (found == collection.record_indexes.end() ||
        !collection.records[found->second].has_value()) return false;
    attach_trace_event(*collection.records[found->second], event);
  }
  for (auto& optional_record : collection.records) {
    if (!optional_record) return false;
    auto& record = *optional_record;
    const bool pre_work = record.terminal_status == "DROPPED_QUEUE_FULL" ||
                          record.terminal_status == "EXPIRED_BEFORE_WORK";
    if (!collection.tracing_enabled) record.stage_status = "TRACE_DISABLED";
    else if (pre_work) {
      record.stage_status = record.trace_terminal_ns ? "NOT_APPLICABLE_PRE_WORK"
          : (collection.runtime_counts.trace_dropped > 0 ? "TRACE_LOSS"
                                                         : "MISSING_UNEXPECTED");
    } else if (record.enqueue_ns && record.dequeue_ns &&
               record.decision_duration_ns && record.worker_start_ns &&
               record.trace_terminal_ns) record.stage_status = "COMPLETE";
    else record.stage_status = collection.runtime_counts.trace_dropped > 0 ||
                                collection.runtime_counts.dispatch_telemetry_dropped > 0
                                     ? "TRACE_LOSS" : "MISSING_UNEXPECTED";
  }
  return true;
}

}

std::optional<RunSummary> finalize_run(RunCollection collection) {
  if (!attach_outcomes(collection) || !attach_dispatch_events(collection) ||
      !attach_trace(collection)) return std::nullopt;
  const auto end_ns = monotonic_now_ns();
  if (end_ns == 0 || end_ns <= collection.start_ns) return std::nullopt;
  std::vector<CompletionRecord> records;
  records.reserve(collection.records.size());
  std::uint64_t checksum = 0;
  for (auto& record : collection.records) {
    if (!record) return std::nullopt;
    checksum ^= record->checksum;
    records.push_back(std::move(*record));
  }
  std::optional<std::size_t> high_water;
  for (const auto& event : collection.trace) {
    if (!high_water || event.queue_depth > *high_water) high_water = event.queue_depth;
  }
  const std::string telemetry = !collection.tracing_enabled ? "TRACE_DISABLED"
       : collection.runtime_counts.trace_dropped > 0 ||
             collection.runtime_counts.dispatch_telemetry_dropped > 0 ||
             collection.runtime_counts.no_ready_idle_telemetry_dropped > 0
           ? "TRACE_LOSS"
           : collection.runtime_counts.dispatch_clock_unavailable > 0 ||
                 collection.runtime_counts.no_ready_idle_clock_unavailable > 0
               ? "CLOCK_UNAVAILABLE" : "COMPLETE";
  return RunSummary{std::move(collection.run_id), collection.offered,
      collection.runtime_counts, std::move(records),
      std::move(collection.dispatch_events), collection.trace.size(),
      end_ns - collection.start_ns, checksum, high_water, telemetry};
}

}
