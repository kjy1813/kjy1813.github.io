#include "runtime_baseline_internal.hpp"
#include "runtime_baseline_collection.hpp"
#include "runtime_release_plan.hpp"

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
  if (options.policy == SchedulingPolicy::FixedLookaheadGuard ||
      options.policy == SchedulingPolicy::ReleaseAwareEdf ||
      options.policy == SchedulingPolicy::ReleaseAwareCostSlack) {
    runtime_options.release_aware = ReleaseAwareOptions{
        options.lookahead_ns, options.release_jitter_ns, options.guard_ns,
        options.max_defer_ns};
    runtime_options.release_forecasts.reserve(plan->size());
    for (std::size_t index = 0; index < plan->size(); ++index) {
      const auto& planned = (*plan)[index];
      runtime_options.release_forecasts.push_back(ReleaseForecast{
          planned.release.release_ns, planned.release.deadline_ns,
          planned.estimated_cost_ns, index, planned.release.id});
    }
  }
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
    return RuntimeRequest{release, actual_release_ns, planned.priority,
                          planned.estimated_cost_ns, plan_index};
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
  return finalize_run(RunCollection{
      std::move(run_id), options.jobs, options.tracing_enabled, start_ns,
      std::move(records), std::move(record_indexes), runtime.terminal_outcomes(),
      runtime.trace_snapshot(), runtime.dispatch_telemetry_snapshot(),
      runtime.counts()});
}

}

ExecutionResult run(const Options& options, std::ostream& csv_output,
                    std::ostream& dispatch_output) {
  ExecutionResult execution;
  execution.trace_collection_status = TraceCollectionStatus::Partial;
  csv_output << "run_id,task_id,sequence,priority,work_iterations,release_ns,actual_release_ns,release_lateness_ns,enqueue_ns,dequeue_ns,worker_start_ns,deadline_ns,work_completion_ns,result_delivery_ns,terminal_ns,response_ns,actual_response_ns,handler_wall_ns,worker_wall_interval_ns,worker_thread_cpu_interval_ns,worker_index,stage_status,result_delivery_semantics,terminal_status,checksum,trace_terminal_ns,enqueue_event_sequence,dequeue_event_sequence,worker_start_event_sequence,terminal_event_sequence,enqueue_order,enqueue_queue_depth,dequeue_queue_depth,worker_start_queue_depth,terminal_queue_depth,enqueue_active_workers,dequeue_active_workers,worker_start_active_workers,terminal_active_workers,observed_queue_depth_high_water,telemetry_status,decision_started_ns,decision_completed_ns,decision_duration_ns\n";
  dispatch_output << "run_id,event_sequence,worker_index,outcome,selected_task_id,selected_sequence,selected_enqueue_order,decision_started_ns,decision_completed_ns,decision_duration_ns,requested_wake_ns,actual_resume_ns,wait_duration_ns,wake_reason,idle_started_ns,no_ready_idle_duration_ns,event_status\n";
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
    for (const auto& event : summary->dispatch_events) {
      if (event.outcome == DispatchTelemetryOutcome::NoReadyIdle) {
        ++execution.no_ready_idle_event_count;
        if (event.idle_started_ns && event.actual_resume_ns) {
          execution.no_ready_idle_duration_ns +=
              *event.actual_resume_ns - *event.idle_started_ns;
        }
      } else if (event.outcome == DispatchTelemetryOutcome::Wait) {
        ++execution.dispatch_event_count;
        ++execution.dispatch_wait_event_count;
        if (event.decision_completed_ns && event.actual_resume_ns) {
          execution.dispatch_wait_duration_ns +=
              *event.actual_resume_ns - *event.decision_completed_ns;
        }
      } else {
        ++execution.dispatch_event_count;
        ++execution.dispatch_selected_event_count;
      }
    }
    execution.dispatch_event_loss_count +=
        summary->runtime_counts.dispatch_telemetry_dropped;
    execution.dispatch_clock_unavailable_count +=
        summary->runtime_counts.dispatch_clock_unavailable;
    execution.no_ready_idle_event_loss_count +=
        summary->runtime_counts.no_ready_idle_telemetry_dropped;
    execution.no_ready_idle_clock_unavailable_count +=
        summary->runtime_counts.no_ready_idle_clock_unavailable;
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
    if (!write_dispatch_records(*summary, dispatch_output)) {
      std::cerr << "dispatch CSV output write failed\n";
      execution.exit_code = 2;
      execution.failure = "dispatch CSV output write failed";
      return execution;
    }
    print_summary(*summary, options.tracing_enabled);
  }
  csv_output.flush();
  dispatch_output.flush();
  if (!csv_output || !dispatch_output) {
    std::cerr << "CSV output flush failed\n";
    execution.exit_code = 2;
    execution.failure = "CSV output flush failed";
    return execution;
  }
  execution.trace_collection_status = TraceCollectionStatus::Complete;
  return execution;
}

}
