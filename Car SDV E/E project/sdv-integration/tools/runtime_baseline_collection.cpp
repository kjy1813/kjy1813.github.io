#include "runtime_baseline_collection.hpp"

#include <algorithm>
#include <limits>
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
      if (outcome.reason ==
          zonalsdv::common::TerminalReason::ResultClockUnknown) {
        return "DROPPED_RESULT_CLOCK_UNKNOWN";
      }
      return "DROPPED";
    case zonalsdv::common::TerminalStatus::Expired:
      if (outcome.reason == zonalsdv::common::TerminalReason::TtlExpiredBeforeWork) {
        return "EXPIRED_BEFORE_WORK";
      }
      if (outcome.reason ==
          zonalsdv::common::TerminalReason::ResultFreshnessLimit) {
        return "EXPIRED_RESULT_FRESHNESS_LIMIT";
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
          stage == TraceStage::ExpiredAfterWork ||
          stage == TraceStage::ResultFreshnessStale ||
          stage == TraceStage::ResultFreshnessUnknown ||
          stage == TraceStage::HandlerFailed;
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

bool attach_freshness_checks(RunCollection& collection) {
  std::set<std::tuple<std::string, std::string, std::uint64_t>> seen;
  for (auto& check : collection.freshness_checks) {
    if (!seen.emplace(check.id.run_id, check.id.task_id, check.id.sequence)
             .second) {
      return false;
    }
    const auto found = collection.record_indexes.find(
        {check.id.task_id, check.id.sequence});
    if (found == collection.record_indexes.end() ||
        !collection.records[found->second].has_value()) {
      return false;
    }
    auto& record = *collection.records[found->second];
    if (record.release.id.run_id != check.id.run_id ||
        !record.result_freshness.has_value() ||
        record.result_freshness_check.has_value() ||
        check.check_timestamp_ns < record.actual_release_ns) {
      return false;
    }
    const auto& consumed = record.result_freshness->source;
    if (check.source.source_id != consumed.source_id ||
        check.source.signal_id != consumed.signal_id ||
        check.source.sequence != consumed.sequence ||
        check.source.source_timestamp_ns != consumed.source_timestamp_ns ||
        check.source.source_clock_domain_id != consumed.source_clock_domain_id) {
      return false;
    }
    const bool terminal_matches =
        (check.outcome == FreshnessOutcome::Valid &&
         (record.terminal_status == "COMPLETED_ON_TIME" ||
          record.terminal_status == "LATE")) ||
        (check.outcome == FreshnessOutcome::Stale &&
         record.terminal_status == "EXPIRED_RESULT_FRESHNESS_LIMIT") ||
        (check.outcome == FreshnessOutcome::Unknown &&
         record.terminal_status == "DROPPED_RESULT_CLOCK_UNKNOWN");
    if (!terminal_matches) return false;
    record.result_freshness_check = std::move(check);
  }
  return collection.freshness_checks.size() ==
         collection.runtime_counts.result_fresh_valid +
             collection.runtime_counts.result_fresh_stale +
             collection.runtime_counts.result_fresh_unknown;
}

bool validate_source_events(const RunCollection& collection) {
  using SourceIdentity = std::pair<std::string, std::string>;
  std::set<SourceIdentity> consumed_sources;
  bool consumed_sample = false;
  for (const auto& optional_record : collection.records) {
    if (!optional_record || !optional_record->result_freshness) continue;
    consumed_sample = true;
    const auto& source = optional_record->result_freshness->source;
    consumed_sources.emplace(source.source_id, source.signal_id);
  }
  if (!consumed_sample) {
    return collection.source_events.empty() &&
           !collection.source_sample_period_ns.has_value();
  }
  if (collection.source_events.empty() || consumed_sources.empty() ||
      !collection.source_sample_period_ns ||
      *collection.source_sample_period_ns == 0) {
    return false;
  }

  std::uint64_t last_release_ns = 0;
  for (const auto& optional_record : collection.records) {
    if (!optional_record) return false;
    last_release_ns =
        std::max(last_release_ns, optional_record->release.release_ns);
  }
  if (last_release_ns < collection.start_ns) return false;
  const auto expected_tick_count =
      (last_release_ns - collection.start_ns) /
          *collection.source_sample_period_ns +
      1;

  std::optional<std::uint64_t> expected_source_sequence{0};
  std::optional<std::uint64_t> previous_observation_ns;
  std::uint64_t observed_tick_count = 0;
  for (std::size_t group_begin = 0;
       group_begin < collection.source_events.size();) {
    const auto scheduled_ns =
        collection.source_events[group_begin].scheduled_generation_ns;
    if (observed_tick_count >= expected_tick_count) return false;
    const auto expected_scheduled_ns =
        collection.start_ns +
        observed_tick_count * *collection.source_sample_period_ns;
    if (scheduled_ns != expected_scheduled_ns) {
      return false;
    }
    std::set<SourceIdentity> tick_sources;
    const auto status = collection.source_events[group_begin].status;
    const auto observation_ns =
        collection.source_events[group_begin].observation_timestamp_ns;
    if (previous_observation_ns && observation_ns < *previous_observation_ns) {
      return false;
    }
    std::optional<std::uint64_t> tick_source_sequence;
    auto group_end = group_begin;
    while (group_end < collection.source_events.size() &&
           collection.source_events[group_end].scheduled_generation_ns ==
               scheduled_ns) {
      const auto& event = collection.source_events[group_end];
      if (event.event_sequence != group_end ||
          event.status != status ||
          event.observation_timestamp_ns != observation_ns ||
          observation_ns < scheduled_ns ||
          !tick_sources.emplace(event.source_id, event.signal_id).second) {
        return false;
      }
      if (status == SourceEventStatus::Generated) {
        if (!event.source_sequence || !event.generation_timestamp_ns ||
            !event.generation_lateness_ns ||
            *event.generation_timestamp_ns != observation_ns ||
            *event.generation_lateness_ns != observation_ns - scheduled_ns) {
          return false;
        }
        if (!tick_source_sequence) tick_source_sequence = event.source_sequence;
        else if (*tick_source_sequence != *event.source_sequence) return false;
      } else if (event.source_sequence || event.generation_timestamp_ns ||
                 event.generation_lateness_ns) {
        return false;
      }
      ++group_end;
    }
    if (tick_sources != consumed_sources) return false;
    if (status == SourceEventStatus::Generated) {
      if (!tick_source_sequence ||
          *tick_source_sequence != *expected_source_sequence) {
        return false;
      }
      ++*expected_source_sequence;
    }
    ++observed_tick_count;
    previous_observation_ns = observation_ns;
    group_begin = group_end;
  }
  if (observed_tick_count != expected_tick_count) return false;

  for (const auto& optional_record : collection.records) {
    if (!optional_record || !optional_record->result_freshness) continue;
    const auto& consumed = optional_record->result_freshness->source;
    const SourceGenerationEvent* latest = nullptr;
    for (const auto& event : collection.source_events) {
      if (event.status == SourceEventStatus::Generated &&
          event.source_id == consumed.source_id &&
          event.signal_id == consumed.signal_id &&
          event.generation_timestamp_ns &&
          *event.generation_timestamp_ns <= optional_record->actual_release_ns) {
        latest = &event;
      }
    }
    if (latest == nullptr || !latest->source_sequence ||
        *latest->source_sequence != consumed.sequence ||
        *latest->generation_timestamp_ns != consumed.source_timestamp_ns) {
      return false;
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

std::optional<ActiveExecutionMetrics> make_active_execution_metrics(
    const RunCollection::ProcessCpuEndpoint& start,
    const RunCollection::ProcessCpuEndpoint& end) {
  ActiveExecutionMetrics metrics{};
  if (start.wall_before_ns && end.wall_after_ns &&
      *end.wall_after_ns >= *start.wall_before_ns) {
    metrics.wall_start_ns = *start.wall_before_ns;
    metrics.wall_end_ns = *end.wall_after_ns;
    metrics.wall_ns = *end.wall_after_ns - *start.wall_before_ns;
  }
  if (start.wall_before_ns && start.wall_after_ns &&
      *start.wall_after_ns >= *start.wall_before_ns) {
    metrics.start_bracket_ns =
        *start.wall_after_ns - *start.wall_before_ns;
  }
  if (end.wall_before_ns && end.wall_after_ns &&
      *end.wall_after_ns >= *end.wall_before_ns) {
    metrics.end_bracket_ns = *end.wall_after_ns - *end.wall_before_ns;
  }
  if (metrics.start_bracket_ns && metrics.end_bracket_ns &&
      *metrics.start_bracket_ns <=
          std::numeric_limits<std::uint64_t>::max() - *metrics.end_bracket_ns) {
    metrics.total_bracket_skew_ns =
        *metrics.start_bracket_ns + *metrics.end_bracket_ns;
  }
  if (start.process_cpu_ns && end.process_cpu_ns &&
      *end.process_cpu_ns >= *start.process_cpu_ns) {
    metrics.process_cpu_ns = *end.process_cpu_ns - *start.process_cpu_ns;
  }
  if (metrics.wall_ns && *metrics.wall_ns > 0 && metrics.process_cpu_ns) {
    metrics.process_cpu_utilization =
        static_cast<double>(*metrics.process_cpu_ns) /
        static_cast<double>(*metrics.wall_ns);
  }
  return metrics;
}

std::optional<RunSummary> finalize_run(RunCollection collection,
                                       const std::uint64_t drain_end_ns) {
  if (!attach_outcomes(collection) || !attach_freshness_checks(collection) ||
      !validate_source_events(collection) ||
      !attach_dispatch_events(collection) ||
      !attach_trace(collection)) return std::nullopt;
  if (drain_end_ns <= collection.start_ns) return std::nullopt;
  const auto active_metrics = make_active_execution_metrics(
      collection.active_start_endpoint, collection.active_end_endpoint);
  if (!active_metrics) return std::nullopt;
  std::vector<CompletionRecord> records;
  records.reserve(collection.records.size());
  std::uint64_t checksum = 0;
  for (auto& record : collection.records) {
    if (!record || !record->terminal_ns ||
        *record->terminal_ns > drain_end_ns) {
      return std::nullopt;
    }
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
        std::move(collection.dispatch_events),
        std::move(collection.source_events), collection.trace.size(),
        drain_end_ns - collection.start_ns, checksum, high_water, telemetry,
        active_metrics->wall_start_ns, active_metrics->wall_end_ns,
        active_metrics->wall_ns, active_metrics->process_cpu_ns,
        active_metrics->process_cpu_utilization,
        active_metrics->start_bracket_ns, active_metrics->end_bracket_ns,
        active_metrics->total_bracket_skew_ns};
}

}
