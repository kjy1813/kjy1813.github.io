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
#include <new>
#include <optional>
#include <iostream>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

constexpr std::uint64_t maximum_source_events = 100'000;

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

std::optional<std::uint64_t> process_cpu_now_ns() {
  timespec timestamp{};
  if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &timestamp) != 0 ||
      timestamp.tv_sec < 0 || timestamp.tv_nsec < 0 ||
      timestamp.tv_nsec >= 1'000'000'000L) {
    return std::nullopt;
  }
  const auto seconds = static_cast<std::uint64_t>(timestamp.tv_sec);
  const auto nanos = static_cast<std::uint64_t>(timestamp.tv_nsec);
  if (seconds > std::numeric_limits<std::uint64_t>::max() / 1'000'000'000ULL ||
      seconds * 1'000'000'000ULL >
          std::numeric_limits<std::uint64_t>::max() - nanos) {
    return std::nullopt;
  }
  return seconds * 1'000'000'000ULL + nanos;
}

RunCollection::ProcessCpuEndpoint sample_process_cpu_endpoint() {
  const auto wall_before_ns = zonalsdv::sdv::monotonic_now_ns();
  const auto process_cpu_ns = process_cpu_now_ns();
  const auto wall_after_ns = zonalsdv::sdv::monotonic_now_ns();
  return RunCollection::ProcessCpuEndpoint{
      wall_before_ns == 0 ? std::nullopt
                          : std::optional<std::uint64_t>{wall_before_ns},
      process_cpu_ns,
      wall_after_ns == 0 ? std::nullopt
                         : std::optional<std::uint64_t>{wall_after_ns}};
}

std::optional<RunSummary> run_repetition(const Options& options,
                                         const std::uint64_t repetition,
                                         const char*& failure) {
  auto run_id = options.run_id + "-r" + std::to_string(repetition + 1);
  if (!zonalsdv::common::is_valid_run_id(run_id)) return std::nullopt;
  std::vector<PlannedRelease> plan;

  RuntimeOptions runtime_options;
  runtime_options.worker_count = static_cast<std::size_t>(options.workers);
  runtime_options.queue_capacity = static_cast<std::size_t>(options.queue_capacity);
  runtime_options.policy = options.policy;
  runtime_options.intervention = options.intervention;
  runtime_options.pcas_forecast_query_cache = options.pcas_forecast_query_cache;
  runtime_options.pcas_static_periodic_metadata = options.pcas_static_periodic_metadata;
  runtime_options.pcas_incremental_periodic_index = options.pcas_incremental_periodic_index;
  runtime_options.mts_eq_level = options.mts_eq_level;
  runtime_options.mts_eq_auto_recovery = options.mts_eq_auto_recovery;
  runtime_options.mts_eq_dual_observation = options.mts_eq_dual_observation;
  runtime_options.tracing_enabled = options.tracing_enabled;
  runtime_options.trace_capacity = static_cast<std::size_t>(options.trace_capacity);
   if (options.policy == SchedulingPolicy::FixedLookaheadGuard ||
       options.policy == SchedulingPolicy::ReleaseAwareEdf ||
       options.policy == SchedulingPolicy::ReleaseAwareCostSlack) {
    runtime_options.release_aware = ReleaseAwareOptions{
        options.lookahead_ns, options.release_jitter_ns, options.guard_ns,
         options.max_defer_ns};
   } else if (options.policy == SchedulingPolicy::Pcas) {
      runtime_options.pcas = PcasOptions{
          ReleaseAwareOptions{options.lookahead_ns, options.release_jitter_ns,
                              options.guard_ns, options.max_defer_ns},
            static_cast<std::size_t>(options.pcas_budget),
            options.pcas_stale_after_ns,
            1000,
            options.intervention,
            options.pcas_prediction_step_budget,
            options.pcas_work_diagnostics};
  }
  VehicleServiceFramework runtime(runtime_options);

  std::vector<std::optional<CompletionRecord>> records(
      static_cast<std::size_t>(options.jobs));
  std::map<std::pair<std::string, std::uint64_t>, std::size_t> record_indexes;
  std::mutex records_mutex;
  std::atomic<bool> clock_failed{false};
  const ServiceHandler handler = [&](const RuntimeRequest& request) {
    const auto work_start_ns = zonalsdv::sdv::monotonic_now_ns();
    if (work_start_ns == 0) {
      clock_failed.store(true);
      return;
    }
    const auto checksum = deterministic_cpu_work(
        plan[record_indexes.at({request.release.id.task_id,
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
  if (!runtime.register_service("cpu", handler) || !runtime.start_paused()) {
    return std::nullopt;
  }

  const auto readiness_ns = zonalsdv::sdv::monotonic_now_ns();
  const auto timeline_anchor_ns = make_timeline_anchor(readiness_ns);
  if (!timeline_anchor_ns ||
      scheduled_start_lead_ns >
          std::numeric_limits<std::uint64_t>::max() - *timeline_anchor_ns) {
    runtime.stop();
    return std::nullopt;
  }
  const auto run_origin_ns = *timeline_anchor_ns + scheduled_start_lead_ns;
  auto planned_releases = make_release_plan(options, run_id, run_origin_ns);
  if (!planned_releases || planned_releases->size() != options.jobs) {
    runtime.stop();
    return std::nullopt;
  }
  plan = std::move(*planned_releases);
  for (std::size_t index = 0; index < plan.size(); ++index) {
    if (!record_indexes
             .emplace(std::make_pair(plan[index].release.id.task_id,
                                     plan[index].release.id.sequence),
                      index)
             .second) {
      runtime.stop();
      return std::nullopt;
    }
  }
   if (options.policy == SchedulingPolicy::FixedLookaheadGuard ||
       options.policy == SchedulingPolicy::ReleaseAwareEdf ||
       options.policy == SchedulingPolicy::ReleaseAwareCostSlack ||
       options.policy == SchedulingPolicy::Pcas) {
    std::vector<ReleaseForecast> forecasts;
    forecasts.reserve(plan.size());
     const auto forecast_observed_at_ns = zonalsdv::sdv::monotonic_now_ns();
     if (forecast_observed_at_ns == 0) {
       runtime.stop();
       return std::nullopt;
     }
     for (std::size_t index = 0; index < plan.size(); ++index) {
       const auto& planned = plan[index];
       forecasts.push_back(ReleaseForecast{
           planned.release.release_ns, planned.release.deadline_ns,
           planned.estimated_cost_ns, index, planned.release.id,
           forecast_observed_at_ns,
           options.pcas_confidence_milli});
    }
     std::vector<PeriodicForecastDescriptor> descriptors;
     if (options.pcas_static_periodic_metadata || options.pcas_incremental_periodic_index ||
         (options.mts_eq_level && *options.mts_eq_level != MtsEqLevel::Reference)) {
       try {
#ifdef SDV_TEST_DESCRIPTOR_FAILURE
         if (options.seed == 1) throw std::bad_alloc{};
#endif
         descriptors.reserve(options.tasks.size());
         for (const auto& task : options.tasks) {
           descriptors.push_back({task.task_id, run_id, run_origin_ns + task.phase_ns,
                                  task.period_ns, task.relative_deadline_ns,
                                  task.burst_size, task.jobs, task.estimated_cost_ns});
#ifdef SDV_TEST_DESCRIPTOR_FAILURE
           if (options.seed == 2) throw std::bad_alloc{};
#endif
         }
       } catch (const std::bad_alloc&) {
         if (!options.mts_eq_level) {
           runtime.stop();
           failure = "PERIODIC_DESCRIPTOR_ALLOCATION_FAILED";
           return std::nullopt;
         }
         descriptors.clear();
         std::cerr << "mts_eq_descriptor_allocation_failure=reference_fallback\n";
       }
     }
     if (!runtime.configure_release_forecasts(std::move(forecasts), std::move(descriptors))) {
      runtime.stop();
      return std::nullopt;
    }
  }

  std::optional<SyntheticSampleProducer> sample_producer;
  if (options.result_freshness_limit_ns.has_value()) {
    const auto last_release_ns = plan.back().release.release_ns;
    const auto generation_ticks =
        (last_release_ns - *timeline_anchor_ns) /
            *options.source_sample_period_ns +
        1;
    if (options.tasks.empty() ||
        generation_ticks > maximum_source_events / options.tasks.size()) {
      runtime.stop();
      return std::nullopt;
    }
    std::vector<SourceDefinition> sources;
    sources.reserve(options.tasks.size());
    for (const auto& task : options.tasks) {
      sources.push_back(SourceDefinition{"synthetic-source-" + task.task_id,
                                         "synthetic.input"});
    }
    sample_producer.emplace(*timeline_anchor_ns, *options.source_sample_period_ns,
                            last_release_ns,
                            std::move(sources));
  }
  const auto setup_completed_ns = zonalsdv::sdv::monotonic_now_ns();
  if (!setup_completed_before_timeline(setup_completed_ns,
                                       *timeline_anchor_ns) ||
      !sleep_until(*timeline_anchor_ns)) {
    runtime.stop();
    return std::nullopt;
  }
  if (!runtime.release_workers()) {
    runtime.stop();
    return std::nullopt;
  }
  const auto workers_released_ns = zonalsdv::sdv::monotonic_now_ns();
  if (workers_released_ns == 0 ||
      workers_released_ns > plan.front().release.release_ns) {
    runtime.stop();
    return std::nullopt;
  }
  const auto active_start_endpoint = sample_process_cpu_endpoint();

  const auto advance_sample_producer = [&](const std::uint64_t release_ns) {
    while (sample_producer.has_value() &&
           sample_producer->next_scheduled_ns() <= release_ns) {
      if (!sleep_until(sample_producer->next_scheduled_ns())) return false;
      const auto observation_ns = zonalsdv::sdv::monotonic_now_ns();
      if (observation_ns == 0 ||
          !sample_producer->observe_wake(observation_ns)) {
        return false;
      }
    }
    return true;
  };

  const auto prepare_request = [&](const std::size_t plan_index)
      -> std::optional<RuntimeRequest> {
    const auto& planned = plan[plan_index];
    const auto& release = planned.release;
    std::optional<ResultFreshnessSpec> result_freshness;
    if (options.result_freshness_limit_ns.has_value()) {
      auto source = sample_producer->latest("synthetic-source-" +
                                            release.id.task_id);
      if (!source.has_value()) return std::nullopt;
      result_freshness = ResultFreshnessSpec{
          std::move(*source),
          "CLOCK_MONOTONIC:runtime_baseline-process",
          *options.result_freshness_limit_ns,
          options.configured_clock_offset_uncertainty_ns,
          options.freshness_uncertainty_limit_ns};
    }
    const auto actual_release_ns = zonalsdv::sdv::monotonic_now_ns();
    if (actual_release_ns == 0) return std::nullopt;
    {
      std::lock_guard lock(records_mutex);
      CompletionRecord record;
      record.release = release;
      record.actual_release_ns = actual_release_ns;
      record.priority = planned.priority;
      record.work_iterations = planned.work_iterations;
      record.result_freshness = result_freshness;
      records[plan_index] = std::move(record);
    }
    return RuntimeRequest{release, actual_release_ns, planned.priority,
                          planned.estimated_cost_ns, plan_index,
                          std::move(result_freshness)};
  };

  if (options.admission_mode == AdmissionMode::PerJob) {
    for (std::size_t plan_index = 0; plan_index < plan.size(); ++plan_index) {
      const auto& release = plan[plan_index].release;
      if (!advance_sample_producer(release.release_ns) ||
          !sleep_until(release.release_ns)) {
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
        if (runtime.counts().worker_allocation_failed) failure = "WORKER_ALLOCATION_FAILURE";
        else if (dispatch_result == DispatchResult::AllocationFailure) failure = "ADMISSION_ALLOCATION_FAILURE";
        return std::nullopt;
      }
    }
  } else {
    for (std::size_t group_begin = 0; group_begin < plan.size();) {
      const auto scheduled_release_ns = plan[group_begin].release.release_ns;
      if (!advance_sample_producer(scheduled_release_ns) ||
          !sleep_until(scheduled_release_ns)) {
        runtime.stop();
        if (runtime.counts().worker_allocation_failed) failure = "WORKER_ALLOCATION_FAILURE";
        return std::nullopt;
      }
      auto group_end = group_begin;
      std::vector<BatchDispatchItem> batch;
      while (group_end < plan.size() &&
             plan[group_end].release.release_ns == scheduled_release_ns) {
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
        if (runtime.counts().worker_allocation_failed) failure = "WORKER_ALLOCATION_FAILURE";
        else if (std::find(dispatch_results.begin(), dispatch_results.end(), DispatchResult::AllocationFailure) !=
                 dispatch_results.end()) failure = "ADMISSION_ALLOCATION_FAILURE";
        return std::nullopt;
      }
      group_begin = group_end;
    }
  }

  if (!runtime.wait_idle(std::chrono::seconds{60})) {
    runtime.stop();
    if (runtime.counts().worker_allocation_failed) failure = "WORKER_ALLOCATION_FAILURE";
    return std::nullopt;
  }
  const auto drain_end_ns = zonalsdv::sdv::monotonic_now_ns();
  if (drain_end_ns == 0) {
    runtime.stop();
    return std::nullopt;
  }
  const auto active_end_endpoint = sample_process_cpu_endpoint();
  runtime.stop();
  if (runtime.counts().worker_allocation_failed) {
    failure = "WORKER_ALLOCATION_FAILURE";
    return std::nullopt;
  }
  if (clock_failed.load()) return std::nullopt;
  auto source_events = sample_producer.has_value()
      ? sample_producer->events()
      : std::vector<SourceGenerationEvent>{};
  return finalize_run(RunCollection{
      std::move(run_id), options.jobs, options.tracing_enabled,
        *timeline_anchor_ns,
        std::move(records), std::move(record_indexes), runtime.terminal_outcomes(),
        runtime.trace_snapshot(), runtime.dispatch_telemetry_snapshot(),
        runtime.counts(), runtime.freshness_checks_snapshot(),
         std::move(source_events), options.source_sample_period_ns,
         active_start_endpoint, active_end_endpoint},
      drain_end_ns);
}

}

ExecutionResult run(const Options& options, std::ostream& csv_output,
                    std::ostream& dispatch_output,
                    std::ostream& pcas_dispatch_output,
                    std::ostream& source_output) {
  ExecutionResult execution;
  execution.trace_collection_status = TraceCollectionStatus::Partial;
  csv_output << "run_id,task_id,sequence,priority,work_iterations,release_ns,actual_release_ns,release_lateness_ns,enqueue_ns,dequeue_ns,worker_start_ns,deadline_ns,work_completion_ns,result_delivery_ns,terminal_ns,response_ns,actual_response_ns,handler_wall_ns,worker_wall_interval_ns,worker_thread_cpu_interval_ns,worker_index,stage_status,result_delivery_semantics,terminal_status,checksum,trace_terminal_ns,enqueue_event_sequence,dequeue_event_sequence,worker_start_event_sequence,terminal_event_sequence,enqueue_order,enqueue_queue_depth,dequeue_queue_depth,worker_start_queue_depth,terminal_queue_depth,enqueue_active_workers,dequeue_active_workers,worker_start_active_workers,terminal_active_workers,observed_queue_depth_high_water,telemetry_status,decision_started_ns,decision_completed_ns,decision_duration_ns,source_id,signal_id,source_sequence,source_timestamp_ns,source_clock_domain_id,result_freshness_limit_ns,result_check_timestamp_ns,result_check_clock_domain_id,clock_comparison_status,configured_clock_offset_uncertainty_ns,freshness_uncertainty_limit_ns,result_age_ns,result_freshness_outcome,result_freshness_reason\n";
  dispatch_output << "run_id,event_sequence,worker_index,outcome,selected_task_id,selected_sequence,selected_enqueue_order,decision_started_ns,decision_completed_ns,decision_duration_ns,requested_wake_ns,actual_resume_ns,wait_duration_ns,wake_reason,idle_started_ns,no_ready_idle_duration_ns,event_status\n";
   pcas_dispatch_output << "run_id,event_sequence,worker_index,outcome,selected_task_id,selected_sequence,selected_enqueue_order,decision_started_ns,decision_completed_ns,decision_duration_ns,requested_wake_ns,actual_resume_ns,wait_duration_ns,wake_reason,idle_started_ns,no_ready_idle_duration_ns,event_status,pcas_action,pcas_fallback_reason,pcas_candidates_evaluated,pcas_baseline_loss_ns,pcas_selected_loss_ns,pcas_execute_loss_ns,pcas_alternative_loss_ns,pcas_wait_loss_ns,pcas_prediction_steps,pcas_prediction_step_budget\n";
  source_output << "run_id,event_sequence,source_id,signal_id,source_sequence,scheduled_generation_ns,observation_timestamp_ns,generation_timestamp_ns,generation_lateness_ns,event_status\n";
  for (std::uint64_t repetition = 0; repetition < options.repetitions; ++repetition) {
    const char* repetition_failure = nullptr;
    const auto summary = run_repetition(options, repetition, repetition_failure);
    if (!summary.has_value()) {
      const auto failure = repetition_failure == nullptr
          ? "runtime baseline failed to configure, dispatch or drain a run"
          : repetition_failure;
      std::cerr << failure << '\n';
      execution.exit_code = 2;
      execution.failure = failure;
      return execution;
    }
    execution.trace_event_count += summary->trace_event_count;
    execution.forecast_cache_counts.forecast_cache_hits += summary->runtime_counts.forecast_cache_hits;
    execution.forecast_cache_counts.forecast_cache_misses += summary->runtime_counts.forecast_cache_misses;
    execution.forecast_cache_counts.forecast_cache_fallbacks += summary->runtime_counts.forecast_cache_fallbacks;
    execution.forecast_cache_counts.forecast_cache_invalidations += summary->runtime_counts.forecast_cache_invalidations;
    execution.forecast_cache_counts.forecast_cache_clock_regressions += summary->runtime_counts.forecast_cache_clock_regressions;
    execution.forecast_cache_counts.static_metadata_builds += summary->runtime_counts.static_metadata_builds;
    execution.forecast_cache_counts.static_metadata_queries += summary->runtime_counts.static_metadata_queries;
    execution.forecast_cache_counts.static_metadata_fallbacks += summary->runtime_counts.static_metadata_fallbacks;
    execution.forecast_cache_counts.incremental_index_builds += summary->runtime_counts.incremental_index_builds;
    execution.forecast_cache_counts.incremental_index_queries += summary->runtime_counts.incremental_index_queries;
    execution.forecast_cache_counts.incremental_index_removals += summary->runtime_counts.incremental_index_removals;
    execution.forecast_cache_counts.incremental_index_fallbacks += summary->runtime_counts.incremental_index_fallbacks;
    execution.forecast_cache_counts.incremental_index_regressions += summary->runtime_counts.incremental_index_regressions;
    execution.forecast_cache_counts.static_metadata_values_prepared += summary->runtime_counts.static_metadata_values_prepared;
    execution.forecast_cache_counts.incremental_index_nodes_prepared += summary->runtime_counts.incremental_index_nodes_prepared;
    execution.forecast_cache_counts.optional_metadata_allocation_failures += summary->runtime_counts.optional_metadata_allocation_failures;
    execution.forecast_cache_counts.acceleration_exception_transitions += summary->runtime_counts.acceleration_exception_transitions;
    execution.forecast_cache_counts.acceleration_exception_jitter += summary->runtime_counts.acceleration_exception_jitter;
    execution.forecast_cache_counts.acceleration_exception_overrun += summary->runtime_counts.acceleration_exception_overrun;
    execution.forecast_cache_counts.acceleration_exception_metadata += summary->runtime_counts.acceleration_exception_metadata;
    execution.forecast_cache_counts.acceleration_exception_mismatch += summary->runtime_counts.acceleration_exception_mismatch;
    execution.forecast_cache_counts.acceleration_exception_unobserved += summary->runtime_counts.acceleration_exception_unobserved;
  execution.forecast_cache_counts.acceleration_exception_reference_queries += summary->runtime_counts.acceleration_exception_reference_queries;
  execution.forecast_cache_counts.mts_eq_recoveries += summary->runtime_counts.mts_eq_recoveries;
  execution.forecast_cache_counts.mts_eq_boundary_hits += summary->runtime_counts.mts_eq_boundary_hits;
  execution.forecast_cache_counts.mts_eq_fast_boundary_hits += summary->runtime_counts.mts_eq_fast_boundary_hits;
  execution.forecast_cache_counts.mts_eq_temporal_builds += summary->runtime_counts.mts_eq_temporal_builds;
  execution.forecast_cache_counts.mts_eq_temporal_uses += summary->runtime_counts.mts_eq_temporal_uses;
  execution.forecast_cache_counts.mts_eq_temporal_reuse_hits += summary->runtime_counts.mts_eq_temporal_reuse_hits;
  execution.forecast_cache_counts.mts_eq_temporal_invalidations += summary->runtime_counts.mts_eq_temporal_invalidations;
  execution.forecast_cache_counts.mts_eq_temporal_commit_checks += summary->runtime_counts.mts_eq_temporal_commit_checks;
  execution.forecast_cache_counts.mts_eq_temporal_commit_reuses += summary->runtime_counts.mts_eq_temporal_commit_reuses;
  execution.forecast_cache_counts.mts_eq_temporal_commit_fallbacks += summary->runtime_counts.mts_eq_temporal_commit_fallbacks;
    execution.trace_loss_count += summary->runtime_counts.trace_dropped;
    for (const auto& event : summary->dispatch_events) {
      if (event.pcas_work.recorded) {
        execution.pcas_work_records.push_back(
            PcasWorkRecord{summary->run_id, event.event_sequence, event.pcas_work});
      }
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
    execution.result_fresh_valid_count +=
        summary->runtime_counts.result_fresh_valid;
    execution.result_fresh_stale_count +=
        summary->runtime_counts.result_fresh_stale;
    execution.result_fresh_unknown_count +=
        summary->runtime_counts.result_fresh_unknown;
    for (const auto& event : summary->source_events) {
      if (event.status == SourceEventStatus::Generated) {
        ++execution.source_generated_event_count;
      } else {
        ++execution.source_missed_event_count;
      }
    }
    execution.offered_count += summary->offered;
    ++execution.active_window_count;
    if (summary->active_window_start_ns) {
      if (!execution.active_first_window_start_ns) {
        execution.active_first_window_start_ns = *summary->active_window_start_ns;
      }
      execution.active_last_window_end_ns = summary->active_window_end_ns;
    }
    if (summary->active_wall_ns) {
      execution.active_wall_ns += *summary->active_wall_ns;
      ++execution.active_wall_known_count;
    }
    if (summary->active_start_bracket_ns && summary->active_end_bracket_ns &&
        summary->active_total_bracket_skew_ns) {
      execution.active_start_bracket_ns += *summary->active_start_bracket_ns;
      execution.active_end_bracket_ns += *summary->active_end_bracket_ns;
      execution.active_total_bracket_skew_ns +=
          *summary->active_total_bracket_skew_ns;
      ++execution.active_bracket_known_count;
    }
    if (summary->active_process_cpu_ns) {
      execution.active_process_cpu_ns += *summary->active_process_cpu_ns;
      ++execution.active_process_cpu_known_count;
    } else {
      ++execution.active_process_cpu_clock_unavailable_count;
    }
    execution.terminal_conservation_count +=
        summary->runtime_counts.completed_on_time +
        summary->runtime_counts.late + summary->runtime_counts.dropped +
        summary->runtime_counts.expired_before_work +
        summary->runtime_counts.expired_after_work +
        summary->runtime_counts.unfinished_after_drain;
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
    if (!write_pcas_dispatch_records(*summary, pcas_dispatch_output)) {
      std::cerr << "PCAS dispatch CSV output write failed\n";
      execution.exit_code = 2;
      execution.failure = "PCAS dispatch CSV output write failed";
      return execution;
    }
    if (!write_source_records(*summary, source_output)) {
      std::cerr << "source sample CSV output write failed\n";
      execution.exit_code = 2;
      execution.failure = "source sample CSV output write failed";
      return execution;
    }
    print_summary(*summary, options.tracing_enabled);
  }
  csv_output.flush();
  dispatch_output.flush();
  pcas_dispatch_output.flush();
  source_output.flush();
  if (!csv_output || !dispatch_output || !pcas_dispatch_output || !source_output) {
    std::cerr << "CSV output flush failed\n";
    execution.exit_code = 2;
    execution.failure = "CSV output flush failed";
    return execution;
  }
  execution.trace_collection_status = TraceCollectionStatus::Complete;
  return execution;
}

}
