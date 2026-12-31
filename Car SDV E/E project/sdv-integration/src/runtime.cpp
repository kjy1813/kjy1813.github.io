#include "sdv/runtime.hpp"

#include <algorithm>
#include <limits>
#include <new>
#include <utility>

namespace zonalsdv::sdv {
namespace {

thread_local const VehicleServiceFramework* active_worker_runtime = nullptr;

}

VehicleServiceFramework::VehicleServiceFramework(RuntimeOptions options)
    : options_(std::move(options)) {
  initialize_release_forecasts();
}

void VehicleServiceFramework::initialize_release_forecasts() {
  release_forecast_index_ready_ = false;
  if (forecast_query_cache_) ++counts_.forecast_cache_invalidations;
  forecast_query_cache_.reset();
  static_forecast_latest_start_.clear();
  incremental_task_positions_.clear();
  incremental_position_tasks_.clear();
  incremental_last_query_ns_.reset();
  std::sort(options_.release_forecasts.begin(), options_.release_forecasts.end(),
            [](const auto& left, const auto& right) {
              if (left.release_ns != right.release_ns) {
                return left.release_ns < right.release_ns;
              }
              return left.forecast_index < right.forecast_index;
            });
  release_forecasts_by_index_.clear();
  release_forecast_positions_.clear();
  release_forecasts_by_index_.reserve(options_.release_forecasts.size());
  release_forecast_positions_.reserve(options_.release_forecasts.size());
  release_forecast_tree_leaves_ = 1;
  while (release_forecast_tree_leaves_ < options_.release_forecasts.size()) {
    release_forecast_tree_leaves_ *= 2;
  }
  const auto missing = std::numeric_limits<std::size_t>::max();
  release_forecast_tree_.assign(release_forecast_tree_leaves_ * 2, missing);
  for (std::size_t position = 0;
       position < options_.release_forecasts.size(); ++position) {
    const auto& forecast = options_.release_forecasts[position];
    release_forecasts_by_index_.emplace(forecast.forecast_index, forecast);
    release_forecast_positions_.emplace(forecast.forecast_index, position);
    release_forecast_tree_[release_forecast_tree_leaves_ + position] = position;
  }
  if (reference_setup_failure_injected_) throw std::bad_alloc{};
  if (options_.release_aware.has_value() || options_.pcas.has_value()) {
    for (auto node = release_forecast_tree_leaves_; node-- > 1;) {
      release_forecast_tree_[node] = choose_forecast_position(
          release_forecast_tree_[node * 2],
          release_forecast_tree_[node * 2 + 1]);
    }
  }
  release_forecast_index_ready_ = true;
  initialize_static_forecast_metadata();
  initialize_forecast_metadata_trust();
}

VehicleServiceFramework::~VehicleServiceFramework() { stop(); }

bool VehicleServiceFramework::wait_idle(const std::chrono::milliseconds timeout) {
  std::unique_lock lock(mutex_);
  const auto reached_terminal_state = became_idle_.wait_for(
      lock, timeout, [this] {
        return counts_.clock_failed ||
               (queue_.empty() && active_workers_ == 0);
      });
  return reached_terminal_state && !counts_.clock_failed && queue_.empty() &&
         active_workers_ == 0;
}

std::uint64_t VehicleServiceFramework::current_time_ns() const {
  return options_.monotonic_clock ? options_.monotonic_clock() : 0;
}

void VehicleServiceFramework::invalidate_clock_locked(
    const std::size_t active_unfinished) {
  if (counts_.clock_failed) {
    counts_.unfinished_after_drain += active_unfinished;
    counts_.deadline_miss_count += active_unfinished;
    return;
  }
  counts_.clock_failed = true;
  const auto unfinished = queue_.size() + active_unfinished;
  counts_.unfinished_after_drain += unfinished;
  counts_.deadline_miss_count += unfinished;
  queue_.clear();
  stopping_ = true;
  became_idle_.notify_all();
  queue_changed_.notify_all();
}

void VehicleServiceFramework::stop() {
  if (active_worker_runtime == this) {
    {
      std::lock_guard lock(mutex_);
      if (!started_) return;
      stopping_ = true;
    }
    queue_changed_.notify_all();
    return;
  }

  std::lock_guard lifecycle_lock(lifecycle_mutex_);
  {
    std::lock_guard lock(mutex_);
    if (!started_) return;
    stopping_ = true;
  }
  queue_changed_.notify_all();
  for (auto& worker : workers_) {
    if (worker.joinable()) worker.join();
  }
  workers_.clear();
  std::lock_guard lock(mutex_);
  started_ = false;
  stopping_ = false;
  ready_worker_count_ = 0;
  workers_paused_ = false;
}

void VehicleServiceFramework::worker_loop(const std::size_t worker_index) {
  active_worker_runtime = this;
  {
    std::unique_lock lock(mutex_);
    if (workers_paused_) {
      ++ready_worker_count_;
      workers_ready_.notify_all();
      queue_changed_.wait(lock, [this] {
        return stopping_ || !workers_paused_;
      });
    }
  }
  for (;;) {
    QueuedRequest queued;
    std::uint64_t handler_started_ns = 0;
    {
      std::unique_lock lock(mutex_);
      if (queue_.empty() && stopping_) {
        active_worker_runtime = nullptr;
        return;
      }
      if (queue_.empty() && !options_.tracing_enabled) {
        queue_changed_.wait(lock,
                            [this] { return stopping_ || !queue_.empty(); });
      } else if (queue_.empty()) {
        const auto idle_started_ns = current_time_ns();
        if (idle_started_ns == 0) {
          ++counts_.no_ready_idle_clock_unavailable;
          invalidate_clock_locked();
          active_worker_runtime = nullptr;
          return;
        }
        queue_changed_.wait(lock,
                            [this] { return stopping_ || !queue_.empty(); });
        const auto actual_resume_ns = current_time_ns();
        if (actual_resume_ns == 0 || actual_resume_ns < idle_started_ns) {
          record_dispatch_telemetry(DispatchTelemetryEvent{
              0, worker_index, DispatchTelemetryOutcome::NoReadyIdle,
              std::nullopt, std::nullopt, std::nullopt, std::nullopt,
              std::nullopt, std::nullopt, DispatchWakeReason::ClockUnavailable,
              idle_started_ns});
          ++counts_.no_ready_idle_clock_unavailable;
          invalidate_clock_locked();
          active_worker_runtime = nullptr;
          return;
        }
        const auto wake_reason = counts_.clock_failed
            ? DispatchWakeReason::ClockUnavailable
            : stopping_ ? DispatchWakeReason::Stopping
                        : DispatchWakeReason::Admission;
        record_dispatch_telemetry(DispatchTelemetryEvent{
            0, worker_index, DispatchTelemetryOutcome::NoReadyIdle,
            std::nullopt, std::nullopt, std::nullopt, std::nullopt,
            std::nullopt, actual_resume_ns, wake_reason, idle_started_ns});
      }
      if (queue_.empty() && stopping_) {
        active_worker_runtime = nullptr;
        return;
      }

      const auto decision_started_ns = current_time_ns();
      if (decision_started_ns == 0) {
        ++counts_.dispatch_clock_unavailable;
        invalidate_clock_locked();
        active_worker_runtime = nullptr;
        return;
      }
      const auto decision = next_dispatch(decision_started_ns);
      const auto decision_completed_ns = current_time_ns();
      if (decision_completed_ns == 0 ||
          decision_completed_ns < decision_started_ns) {
        ++counts_.dispatch_clock_unavailable;
        invalidate_clock_locked();
        active_worker_runtime = nullptr;
        return;
      }
      if (!decision.selected_index.has_value()) {
        const auto wake_ns = *decision.wake_ns;
        auto wake_status = std::cv_status::timeout;
        if (wake_ns > decision_completed_ns) {
          wake_status = queue_changed_.wait_for(
              lock, std::chrono::nanoseconds{wake_ns - decision_completed_ns});
        }
        const auto actual_resume_ns = current_time_ns();
        if (actual_resume_ns == 0 ||
            actual_resume_ns < decision_completed_ns) {
          record_dispatch_telemetry(DispatchTelemetryEvent{
              0, worker_index, DispatchTelemetryOutcome::Wait, std::nullopt,
               std::nullopt, decision_started_ns, decision_completed_ns, wake_ns,
               std::nullopt, DispatchWakeReason::ClockUnavailable,
               std::nullopt, decision.pcas_action, decision.pcas_fallback_reason,
               decision.pcas_candidates_evaluated, decision.pcas_baseline_loss_ns,
                decision.pcas_selected_loss_ns, decision.pcas_execute_loss_ns,
                 decision.pcas_alternative_loss_ns, decision.pcas_wait_loss_ns,
                 decision.pcas_prediction_steps,
                  decision.pcas_prediction_step_budget, decision.pcas_work});
          ++counts_.dispatch_clock_unavailable;
          invalidate_clock_locked();
          active_worker_runtime = nullptr;
          return;
        }
        const auto wake_reason = stopping_
            ? DispatchWakeReason::Stopping
            : wake_status == std::cv_status::timeout
                ? DispatchWakeReason::RequestedDeadline
                : DispatchWakeReason::NotifiedOrSpurious;
        record_dispatch_telemetry(DispatchTelemetryEvent{
            0, worker_index, DispatchTelemetryOutcome::Wait, std::nullopt,
            std::nullopt, decision_started_ns, decision_completed_ns, wake_ns,
            actual_resume_ns, wake_reason, std::nullopt, decision.pcas_action,
            decision.pcas_fallback_reason, decision.pcas_candidates_evaluated,
              decision.pcas_baseline_loss_ns, decision.pcas_selected_loss_ns,
              decision.pcas_execute_loss_ns, decision.pcas_alternative_loss_ns,
              decision.pcas_wait_loss_ns, decision.pcas_prediction_steps,
               decision.pcas_prediction_step_budget, decision.pcas_work});
        continue;
      }
      const auto selected = queue_.begin() +
                            static_cast<std::ptrdiff_t>(*decision.selected_index);
      const auto selected_id = selected->request.release.id;
      const auto selected_enqueue_order = selected->enqueue_order;
      record_dispatch_telemetry(DispatchTelemetryEvent{
          0, worker_index, DispatchTelemetryOutcome::Selected, selected_id,
          selected_enqueue_order, decision_started_ns, decision_completed_ns,
          std::nullopt, std::nullopt, DispatchWakeReason::NotApplicable,
           std::nullopt, decision.pcas_action, decision.pcas_fallback_reason,
           decision.pcas_candidates_evaluated, decision.pcas_baseline_loss_ns,
             decision.pcas_selected_loss_ns, decision.pcas_execute_loss_ns,
             decision.pcas_alternative_loss_ns, decision.pcas_wait_loss_ns,
             decision.pcas_prediction_steps,
              decision.pcas_prediction_step_budget, decision.pcas_work});
      queued = std::move(*selected);
      queue_.erase(selected);
      if (options_.release_aware.has_value() || options_.pcas.has_value()) {
        observe_forecast_locked(queued.request.forecast_index);
      }
      const auto dequeued_ns = current_time_ns();
      if (dequeued_ns == 0 || dequeued_ns < decision_completed_ns) {
        ++counts_.dispatch_clock_unavailable;
        invalidate_clock_locked(1);
        active_worker_runtime = nullptr;
        return;
      }
      ++active_workers_;
      record_trace(queued.request.release.id, TraceStage::Dequeued,
                   queued.enqueue_order, worker_index, dequeued_ns,
                   decision_started_ns, decision_completed_ns);

      if (queued.request.release.ttl_expiry_ns.has_value() &&
          dequeued_ns >= *queued.request.release.ttl_expiry_ns) {
        --active_workers_;
        ++counts_.expired_before_work;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Expired,
            zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
            dequeued_ns, std::nullopt, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::ExpiredBeforeWork,
                     queued.enqueue_order, worker_index, dequeued_ns);
        if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
        continue;
      }
      const auto started_ns = current_time_ns();
      if (started_ns == 0 || started_ns < dequeued_ns) {
        --active_workers_;
        ++counts_.dispatch_clock_unavailable;
        invalidate_clock_locked(1);
        active_worker_runtime = nullptr;
        return;
      }
      const auto started_thread_cpu_ns = options_.tracing_enabled
          ? options_.thread_cpu_clock()
          : std::optional<std::uint64_t>{};
      record_trace(queued.request.release.id, TraceStage::Started,
                   queued.enqueue_order, worker_index, started_ns,
                   std::nullopt, std::nullopt, &started_thread_cpu_ns);
      handler_started_ns = started_ns;
    }

    bool handler_succeeded = true;
    try {
      queued.handler(queued.request);
    } catch (...) {
      handler_succeeded = false;
    }
    const auto completed_ns = current_time_ns();
    const auto completed_thread_cpu_ns = options_.tracing_enabled
        ? options_.thread_cpu_clock()
        : std::optional<std::uint64_t>{};

    {
      std::lock_guard lock(mutex_);
      --active_workers_;
       if (completed_ns == 0 || completed_ns < handler_started_ns) {
        invalidate_clock_locked(1);
        active_worker_runtime = nullptr;
         return;
       }
      if (options_.policy == SchedulingPolicy::Pcas &&
          completed_ns - handler_started_ns > queued.request.estimated_cost_ns) {
        invalidate_pcas_acceleration_locked(AccelerationException::Overrun);
      }
      if (!handler_succeeded) {
        ++counts_.handler_failures;
        ++counts_.dropped;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Dropped,
            zonalsdv::common::TerminalReason::HandlerFailed,
            completed_ns, std::nullopt, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::HandlerFailed,
                     queued.enqueue_order, worker_index, completed_ns,
                     std::nullopt, std::nullopt, &completed_thread_cpu_ns);
      } else if (queued.request.release.ttl_expiry_ns.has_value() &&
                 completed_ns >= *queued.request.release.ttl_expiry_ns) {
        ++counts_.expired_after_work;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Expired,
            zonalsdv::common::TerminalReason::TtlExpiredAfterWork,
            completed_ns, completed_ns, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::ExpiredAfterWork,
                     queued.enqueue_order, worker_index, completed_ns,
                     std::nullopt, std::nullopt, &completed_thread_cpu_ns);
      } else if (queued.request.result_freshness.has_value()) {
        auto freshness = evaluate_result_freshness(
            queued.request.release.id, *queued.request.result_freshness,
            completed_ns);
        const auto freshness_outcome = freshness.outcome;
        freshness_checks_.push_back(std::move(freshness));
        if (freshness_outcome == FreshnessOutcome::Stale) {
          ++counts_.result_fresh_stale;
          ++counts_.expired_after_work;
          ++counts_.deadline_miss_count;
          record_terminal(zonalsdv::common::TerminalOutcome{
              queued.request.release.id,
              zonalsdv::common::TerminalStatus::Expired,
              zonalsdv::common::TerminalReason::ResultFreshnessLimit,
              completed_ns, completed_ns, std::nullopt});
          record_trace(queued.request.release.id,
                       TraceStage::ResultFreshnessStale,
                       queued.enqueue_order, worker_index, completed_ns,
                       std::nullopt, std::nullopt,
                       &completed_thread_cpu_ns);
        } else if (freshness_outcome == FreshnessOutcome::Unknown) {
          ++counts_.result_fresh_unknown;
          ++counts_.dropped;
          ++counts_.deadline_miss_count;
          record_terminal(zonalsdv::common::TerminalOutcome{
              queued.request.release.id,
              zonalsdv::common::TerminalStatus::Dropped,
              zonalsdv::common::TerminalReason::ResultClockUnknown,
              completed_ns, completed_ns, std::nullopt});
          record_trace(queued.request.release.id,
                       TraceStage::ResultFreshnessUnknown,
                       queued.enqueue_order, worker_index, completed_ns,
                       std::nullopt, std::nullopt,
                       &completed_thread_cpu_ns);
        } else if (completed_ns <= queued.request.release.deadline_ns) {
          ++counts_.result_fresh_valid;
          ++counts_.completed_on_time;
          record_terminal(zonalsdv::common::TerminalOutcome{
              queued.request.release.id,
              zonalsdv::common::TerminalStatus::CompletedOnTime, std::nullopt,
              completed_ns, completed_ns, completed_ns});
          record_trace(queued.request.release.id, TraceStage::CompletedOnTime,
                       queued.enqueue_order, worker_index, completed_ns,
                       std::nullopt, std::nullopt,
                       &completed_thread_cpu_ns);
        } else {
          ++counts_.result_fresh_valid;
          ++counts_.late;
          ++counts_.deadline_miss_count;
          record_terminal(zonalsdv::common::TerminalOutcome{
              queued.request.release.id,
              zonalsdv::common::TerminalStatus::Late, std::nullopt,
              completed_ns, completed_ns, completed_ns});
          record_trace(queued.request.release.id, TraceStage::Late,
                       queued.enqueue_order, worker_index, completed_ns,
                       std::nullopt, std::nullopt,
                       &completed_thread_cpu_ns);
        }
      } else if (completed_ns <= queued.request.release.deadline_ns) {
        ++counts_.completed_on_time;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id,
            zonalsdv::common::TerminalStatus::CompletedOnTime, std::nullopt,
            completed_ns, completed_ns, completed_ns});
        record_trace(queued.request.release.id, TraceStage::CompletedOnTime,
                     queued.enqueue_order, worker_index, completed_ns,
                     std::nullopt, std::nullopt, &completed_thread_cpu_ns);
      } else {
        ++counts_.late;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Late,
            std::nullopt, completed_ns, completed_ns, completed_ns});
        record_trace(queued.request.release.id, TraceStage::Late,
                     queued.enqueue_order, worker_index, completed_ns,
                     std::nullopt, std::nullopt, &completed_thread_cpu_ns);
      }
      if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
    }
  }
}

}
