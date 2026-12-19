#include "runtime_baseline_internal.hpp"

#include "cp02/workload.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

using zonalsdv::common::JobRelease;
using zonalsdv::common::Nanoseconds;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::BatchDispatchItem;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::ServiceHandler;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::deterministic_cpu_work;

constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;

struct PlannedRelease {
  JobRelease release;
  std::int32_t priority;
  std::uint64_t work_iterations;
  std::size_t task_order;
};

bool sleep_until(const Nanoseconds timestamp_ns) {
  const auto seconds = timestamp_ns / 1'000'000'000ULL;
  if (seconds > static_cast<std::uint64_t>(
                    std::numeric_limits<time_t>::max())) {
    return false;
  }
  const timespec timestamp{
      static_cast<time_t>(seconds),
      static_cast<long>(timestamp_ns % 1'000'000'000ULL)};
  int result = 0;
  do {
    result = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &timestamp, nullptr);
  } while (result == EINTR);
  return result == 0;
}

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

std::optional<std::vector<PlannedRelease>> make_release_plan(
    const Options& options, const std::string& run_id,
    const std::uint64_t origin_ns) {
  std::vector<PlannedRelease> plan;
  plan.reserve(static_cast<std::size_t>(options.jobs));
  for (std::size_t task_order = 0; task_order < options.tasks.size(); ++task_order) {
    const auto& task = options.tasks[task_order];
    for (std::uint64_t sequence = 0; sequence < task.jobs; ++sequence) {
      const auto group = sequence / task.burst_size;
      if (group > maximum_run_duration_ns / task.period_ns) return std::nullopt;
      const auto offset = group * task.period_ns;
      if (task.phase_ns > maximum_run_duration_ns - offset ||
          origin_ns > std::numeric_limits<std::uint64_t>::max() -
                          task.phase_ns - offset) {
        return std::nullopt;
      }
      const auto release_ns = origin_ns + task.phase_ns + offset;
      if (release_ns > std::numeric_limits<std::uint64_t>::max() -
                           task.relative_deadline_ns) {
        return std::nullopt;
      }
      plan.push_back(PlannedRelease{
          JobRelease{{task.task_id, sequence, run_id}, release_ns,
                     release_ns + task.relative_deadline_ns, std::nullopt},
          task.priority, task.work_iterations, task_order});
    }
  }
  std::stable_sort(plan.begin(), plan.end(), [](const PlannedRelease& left,
                                                 const PlannedRelease& right) {
    if (left.release.release_ns != right.release.release_ns) {
      return left.release.release_ns < right.release.release_ns;
    }
    if (left.task_order != right.task_order) return left.task_order < right.task_order;
    return left.release.id.sequence < right.release.id.sequence;
  });
  return plan;
}

std::optional<RunSummary> run_repetition(const Options& options,
                                         const std::uint64_t repetition) {
  auto run_id = options.run_id + "-r" + std::to_string(repetition + 1);
  if (!zonalsdv::common::is_valid_run_id(run_id)) return std::nullopt;

  const auto start_ns = zonalsdv::sdv::monotonic_now_ns();
  if (start_ns == 0 ||
      scheduled_start_lead_ns >
          std::numeric_limits<std::uint64_t>::max() - start_ns) {
    return std::nullopt;
  }
  const auto run_origin_ns = start_ns + scheduled_start_lead_ns;
  const auto plan = make_release_plan(options, run_id, run_origin_ns);
  if (!plan.has_value() || plan->size() != options.jobs) return std::nullopt;

  RuntimeOptions runtime_options;
  runtime_options.worker_count = static_cast<std::size_t>(options.workers);
  runtime_options.queue_capacity = static_cast<std::size_t>(options.queue_capacity);
  runtime_options.policy = options.policy;
  runtime_options.tracing_enabled = options.tracing_enabled;
  runtime_options.trace_capacity = static_cast<std::size_t>(options.trace_capacity);
  VehicleServiceFramework runtime(runtime_options);

  std::vector<std::optional<CompletionRecord>> records(
      static_cast<std::size_t>(options.jobs));
  std::map<std::pair<std::string, std::uint64_t>, std::size_t> record_indexes;
  for (std::size_t index = 0; index < plan->size(); ++index) {
    record_indexes.emplace(
        std::make_pair((*plan)[index].release.id.task_id,
                       (*plan)[index].release.id.sequence),
        index);
  }
  std::mutex records_mutex;
  std::atomic<bool> clock_failed{false};
  const ServiceHandler handler = [&](const RuntimeRequest& request) {
    const auto work_start_ns = zonalsdv::sdv::monotonic_now_ns();
    if (work_start_ns == 0) {
      clock_failed.store(true);
      return;
    }
    const auto checksum = deterministic_cpu_work(
        (*plan)[record_indexes.at({request.release.id.task_id,
                                  request.release.id.sequence})]
            .work_iterations,
        options.seed + record_indexes.at({request.release.id.task_id,
                                          request.release.id.sequence}) +
            repetition + 1);
    const auto index = record_indexes.at(
        {request.release.id.task_id, request.release.id.sequence});
    std::lock_guard lock(records_mutex);
    if (records[index].has_value()) {
      records[index]->work_start_ns = work_start_ns;
      records[index]->checksum = checksum;
    }
  };
  if (!runtime.register_service("cpu", handler) || !runtime.start()) {
    return std::nullopt;
  }

  const auto prepare_request = [&](const std::size_t plan_index)
      -> std::optional<RuntimeRequest> {
    const auto& planned = (*plan)[plan_index];
    const auto& release = planned.release;
    const auto actual_release_ns = zonalsdv::sdv::monotonic_now_ns();
    if (actual_release_ns == 0) return std::nullopt;
    {
      std::lock_guard lock(records_mutex);
      CompletionRecord record;
      record.release = release;
      record.actual_release_ns = actual_release_ns;
      record.priority = planned.priority;
      record.work_iterations = planned.work_iterations;
      records[plan_index] = std::move(record);
    }
    return RuntimeRequest{release, actual_release_ns, planned.priority};
  };

  if (options.admission_mode == AdmissionMode::PerJob) {
    for (std::size_t plan_index = 0; plan_index < plan->size(); ++plan_index) {
      const auto& release = (*plan)[plan_index].release;
      if (!sleep_until(release.release_ns)) {
        runtime.stop();
        return std::nullopt;
      }
      auto request = prepare_request(plan_index);
      if (!request) {
        runtime.stop();
        return std::nullopt;
      }
      const auto dispatch_result = runtime.dispatch("cpu", std::move(*request));
      if (dispatch_result == DispatchResult::Accepted) continue;
      if (dispatch_result != DispatchResult::QueueFull) {
        runtime.stop();
        return std::nullopt;
      }
    }
  } else {
    for (std::size_t group_begin = 0; group_begin < plan->size();) {
      const auto scheduled_release_ns = (*plan)[group_begin].release.release_ns;
      if (!sleep_until(scheduled_release_ns)) {
        runtime.stop();
        return std::nullopt;
      }
      auto group_end = group_begin;
      std::vector<BatchDispatchItem> batch;
      while (group_end < plan->size() &&
             (*plan)[group_end].release.release_ns == scheduled_release_ns) {
        auto request = prepare_request(group_end);
        if (!request) {
          runtime.stop();
          return std::nullopt;
        }
        batch.push_back(BatchDispatchItem{"cpu", std::move(*request)});
        ++group_end;
      }
      const auto dispatch_results =
          runtime.dispatch_same_release_batch(std::move(batch));
      if (dispatch_results.size() != group_end - group_begin ||
          std::any_of(dispatch_results.begin(), dispatch_results.end(),
                      [](const auto result) {
                        return result != DispatchResult::Accepted &&
                               result != DispatchResult::QueueFull;
                      })) {
        runtime.stop();
        return std::nullopt;
      }
      group_begin = group_end;
    }
  }

  if (!runtime.wait_idle(std::chrono::seconds{60})) {
    runtime.stop();
    return std::nullopt;
  }
  runtime.stop();
  if (clock_failed.load()) return std::nullopt;
  const auto outcomes = runtime.terminal_outcomes();
  if (outcomes.size() != records.size()) return std::nullopt;
  for (const auto& outcome : outcomes) {
    const auto found = record_indexes.find({outcome.id.task_id, outcome.id.sequence});
    if (found == record_indexes.end()) return std::nullopt;
    const auto index = found->second;
    if (index >= records.size() || !records[index].has_value() ||
        records[index]->release.id.run_id != outcome.id.run_id ||
        records[index]->release.id.task_id != outcome.id.task_id ||
        records[index]->release.id.sequence != outcome.id.sequence) {
      return std::nullopt;
    }
    auto& record = *records[index];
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
  const auto trace = runtime.trace_snapshot();
  for (const auto& event : trace) {
    const auto found = record_indexes.find({event.id.task_id, event.id.sequence});
    if (found == record_indexes.end() || !records[found->second].has_value()) {
      return std::nullopt;
    }
    auto& record = *records[found->second];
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
        if (event.thread_cpu_timestamp_ns) {
          record.worker_thread_cpu_start_ns = *event.thread_cpu_timestamp_ns;
        }
        break;
      default:
        if (terminal_stage(event.stage)) {
          record.trace_terminal_ns = event.timestamp_ns;
          record.terminal_event_sequence = event.event_sequence;
          record.terminal_queue_depth = event.queue_depth;
          record.terminal_active_workers = event.active_workers;
          if (record.worker_start_ns && event.timestamp_ns >= *record.worker_start_ns) {
            record.worker_wall_interval_ns =
                event.timestamp_ns - *record.worker_start_ns;
          }
          if (record.worker_thread_cpu_start_ns &&
              event.thread_cpu_timestamp_ns &&
              *event.thread_cpu_timestamp_ns >=
                  *record.worker_thread_cpu_start_ns) {
            record.worker_thread_cpu_interval_ns =
                *event.thread_cpu_timestamp_ns -
                *record.worker_thread_cpu_start_ns;
          } else {
            record.worker_thread_cpu_interval_ns.reset();
          }
        }
        break;
    }
  }
  const auto trace_loss = runtime.counts().trace_dropped;
  for (auto& optional_record : records) {
    if (!optional_record) return std::nullopt;
    auto& record = *optional_record;
    const bool pre_work = record.terminal_status == "DROPPED_QUEUE_FULL" ||
                          record.terminal_status == "EXPIRED_BEFORE_WORK";
    if (!options.tracing_enabled) {
      record.stage_status = "TRACE_DISABLED";
    } else if (pre_work) {
      record.stage_status = record.trace_terminal_ns ? "NOT_APPLICABLE_PRE_WORK"
                                               : (trace_loss > 0 ? "TRACE_LOSS"
                                                                 : "MISSING_UNEXPECTED");
    } else if (record.enqueue_ns && record.dequeue_ns && record.worker_start_ns &&
               record.trace_terminal_ns) {
      record.stage_status = "COMPLETE";
    } else {
      record.stage_status = trace_loss > 0 ? "TRACE_LOSS" : "MISSING_UNEXPECTED";
    }
  }
  const auto end_ns = zonalsdv::sdv::monotonic_now_ns();
  if (end_ns == 0 || end_ns <= start_ns) return std::nullopt;
  const auto elapsed_ns = end_ns - start_ns;
  if (elapsed_ns == 0) return std::nullopt;

  std::vector<CompletionRecord> completed_records;
  completed_records.reserve(static_cast<std::size_t>(options.jobs));
  std::uint64_t checksum = 0;
  for (auto& record : records) {
    if (!record.has_value()) return std::nullopt;
    checksum ^= record->checksum;
    completed_records.push_back(std::move(*record));
  }
  const auto runtime_counts = runtime.counts();
  std::optional<std::size_t> observed_queue_depth_high_water;
  for (const auto& event : trace) {
    if (!observed_queue_depth_high_water ||
        event.queue_depth > *observed_queue_depth_high_water) {
      observed_queue_depth_high_water = event.queue_depth;
    }
  }
  const std::string telemetry_status =
      !options.tracing_enabled ? "TRACE_DISABLED"
      : runtime_counts.trace_dropped > 0 ? "TRACE_LOSS"
                                         : "COMPLETE";
  return RunSummary{std::move(run_id), options.jobs, runtime_counts,
                    std::move(completed_records), trace.size(), elapsed_ns,
                    checksum, observed_queue_depth_high_water,
                    telemetry_status};
}

}

ExecutionResult run(const Options& options, std::ostream& csv_output) {
  ExecutionResult execution;
  execution.trace_collection_status = TraceCollectionStatus::Partial;
  csv_output << "run_id,task_id,sequence,priority,work_iterations,release_ns,actual_release_ns,release_lateness_ns,enqueue_ns,dequeue_ns,worker_start_ns,deadline_ns,work_completion_ns,result_delivery_ns,terminal_ns,response_ns,actual_response_ns,handler_wall_ns,worker_wall_interval_ns,worker_thread_cpu_interval_ns,worker_index,stage_status,result_delivery_semantics,terminal_status,checksum,trace_terminal_ns,enqueue_event_sequence,dequeue_event_sequence,worker_start_event_sequence,terminal_event_sequence,enqueue_order,enqueue_queue_depth,dequeue_queue_depth,worker_start_queue_depth,terminal_queue_depth,enqueue_active_workers,dequeue_active_workers,worker_start_active_workers,terminal_active_workers,observed_queue_depth_high_water,telemetry_status\n";
  for (std::uint64_t repetition = 0; repetition < options.repetitions; ++repetition) {
    const auto summary = run_repetition(options, repetition);
    if (!summary.has_value()) {
      std::cerr << "runtime baseline failed to configure, dispatch or drain a run\n";
      execution.exit_code = 2;
      execution.failure = "runtime baseline failed to configure, dispatch or drain a run";
      return execution;
    }
    execution.trace_event_count += summary->trace_event_count;
    execution.trace_loss_count += summary->runtime_counts.trace_dropped;
    if (summary->observed_queue_depth_high_water &&
        (!execution.observed_queue_depth_high_water ||
         *summary->observed_queue_depth_high_water >
             *execution.observed_queue_depth_high_water)) {
      execution.observed_queue_depth_high_water =
          summary->observed_queue_depth_high_water;
    }
    if (summary->telemetry_status == "TRACE_LOSS" ||
        execution.telemetry_status == "TRACE_LOSS") {
      execution.telemetry_status = "TRACE_LOSS";
    } else if (summary->telemetry_status == "TRACE_DISABLED") {
      execution.telemetry_status = "TRACE_DISABLED";
    } else if (execution.telemetry_status == "NOT_STARTED") {
      execution.telemetry_status = "COMPLETE";
    }
    ++execution.completed_repetitions;
    if (!write_csv_records(*summary, csv_output)) {
      std::cerr << "CSV output write failed\n";
      execution.exit_code = 2;
      execution.failure = "CSV output write failed";
      return execution;
    }
    print_summary(*summary, options.tracing_enabled);
  }
  csv_output.flush();
  if (!csv_output) {
    std::cerr << "CSV output flush failed\n";
    execution.exit_code = 2;
    execution.failure = "CSV output flush failed";
    return execution;
  }
  execution.trace_collection_status = TraceCollectionStatus::Complete;
  return execution;
}

}
