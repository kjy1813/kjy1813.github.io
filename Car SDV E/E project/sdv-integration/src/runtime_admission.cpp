#include "sdv/runtime.hpp"

#include <algorithm>
#include <new>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace zonalsdv::sdv {
namespace {

bool valid_request(const RuntimeRequest& request, const std::uint64_t now_ns) {
  const auto& release = request.release;
  return zonalsdv::common::is_valid_run_id(release.id.run_id) &&
         !release.id.task_id.empty() && release.deadline_ns > release.release_ns &&
         request.actual_release_ns >= release.release_ns &&
         now_ns != 0 && request.actual_release_ns <= now_ns &&
          (!release.ttl_expiry_ns.has_value() ||
           *release.ttl_expiry_ns > release.release_ns) &&
          (!request.result_freshness.has_value() ||
           valid_result_freshness_spec(release.id, request.actual_release_ns,
                                       *request.result_freshness));
}

bool release_aware_policy(const SchedulingPolicy policy) {
  return policy == SchedulingPolicy::FixedLookaheadGuard ||
         policy == SchedulingPolicy::ReleaseAwareEdf ||
         policy == SchedulingPolicy::ReleaseAwareCostSlack ||
         policy == SchedulingPolicy::Pcas;
}

bool same_job_id(const zonalsdv::common::JobId& left,
                 const zonalsdv::common::JobId& right) {
  return left.run_id == right.run_id && left.task_id == right.task_id &&
         left.sequence == right.sequence;
}

bool valid_release_aware_options(const RuntimeOptions& options) {
  if (!release_aware_policy(options.policy)) {
    return !options.release_aware.has_value() &&
           !options.pcas.has_value() &&
           options.release_forecasts.empty();
  }
  const auto* release_options = options.policy == SchedulingPolicy::Pcas
      ? (options.pcas ? &options.pcas->release_aware : nullptr)
      : (options.release_aware ? &*options.release_aware : nullptr);
  if (options.worker_count != 1 || release_options == nullptr ||
      (options.policy == SchedulingPolicy::Pcas &&
       (options.pcas->counterfactual_budget == 0 ||
        options.pcas->counterfactual_budget > max_release_forecast_count ||
        options.pcas->forecast_stale_after_ns == 0 ||
        options.pcas->forecast_stale_after_ns > max_release_aware_interval_ns)) ||
      options.release_forecasts.size() > max_release_forecast_count ||
      release_options->lookahead_ns == 0 ||
      release_options->max_defer_ns == 0 ||
      (options.policy == SchedulingPolicy::FixedLookaheadGuard &&
       release_options->lookahead_ns < release_options->guard_ns) ||
      release_options->lookahead_ns > max_release_aware_interval_ns ||
      release_options->release_jitter_ns > max_release_aware_interval_ns ||
      release_options->guard_ns > max_release_aware_interval_ns ||
      release_options->max_defer_ns > max_release_aware_interval_ns) {
    return false;
  }
  std::unordered_set<std::uint64_t> forecast_indices;
  std::unordered_map<
      std::string,
      std::unordered_map<std::string, std::unordered_set<std::uint64_t>>>
      forecast_ids;
  forecast_indices.reserve(options.release_forecasts.size());
  const bool cost_aware =
      options.policy != SchedulingPolicy::FixedLookaheadGuard;
  for (const auto& forecast : options.release_forecasts) {
    if (forecast.release_ns >= forecast.deadline_ns ||
        (cost_aware && forecast.estimated_cost_ns == 0) ||
        !zonalsdv::common::is_valid_run_id(forecast.id.run_id) ||
        forecast.id.task_id.empty() ||
        !forecast_indices.insert(forecast.forecast_index).second ||
        !forecast_ids[forecast.id.run_id][forecast.id.task_id]
             .insert(forecast.id.sequence)
             .second) {
      return false;
    }
    if (cost_aware) {
      const auto interval_ns = forecast.deadline_ns - forecast.release_ns;
      if (forecast.estimated_cost_ns > interval_ns ||
          release_options->guard_ns >
               interval_ns - forecast.estimated_cost_ns) {
        return false;
      }
    }
  }
  return true;
}

}

bool VehicleServiceFramework::register_service(std::string service_id,
                                               ServiceHandler handler) {
  if (service_id.empty() || !handler) return false;
  std::lock_guard lock(mutex_);
  if (started_ || stopping_) return false;
  return services_.emplace(std::move(service_id), std::move(handler)).second;
}

bool VehicleServiceFramework::start() {
  return start_impl(false);
}

bool VehicleServiceFramework::start_paused() {
  return start_impl(true);
}

bool VehicleServiceFramework::start_impl(const bool pause_workers) {
  std::lock_guard lifecycle_lock(lifecycle_mutex_);
  std::unique_lock lock(mutex_);
  if (started_ || stopping_ || !queue_.empty() || active_workers_ != 0 ||
      !workers_.empty() || options_.worker_count == 0 ||
      options_.worker_count > max_worker_count || options_.queue_capacity == 0 ||
      options_.queue_capacity > max_queue_capacity ||
      options_.trace_capacity > max_trace_capacity ||
      !options_.monotonic_clock || !options_.thread_cpu_clock ||
      counts_.clock_failed || counts_.worker_allocation_failed ||
      (!options_.release_forecasts.empty() && !release_forecast_index_ready_) ||
      !valid_release_aware_options(options_)) {
    return false;
  }
  invalidate_mts_temporal_locked();
  started_ = true;
  stopping_ = false;
  ready_worker_count_ = 0;
  workers_paused_ = pause_workers;
  try {
    workers_.reserve(options_.worker_count);
    for (std::size_t index = 0; index < options_.worker_count; ++index) {
      workers_.emplace_back([this, index] { worker_loop(index); });
    }
  } catch (...) {
    stopping_ = true;
    lock.unlock();
    queue_changed_.notify_all();
    for (auto& worker : workers_) {
      if (worker.joinable()) worker.join();
    }
    lock.lock();
    workers_.clear();
    started_ = false;
    stopping_ = false;
    ready_worker_count_ = 0;
    invalidate_mts_temporal_locked();
    workers_paused_ = false;
    return false;
  }
  if (pause_workers) {
    workers_ready_.wait(lock, [this] {
      return ready_worker_count_ == workers_.size();
    });
  }
  return true;
}

bool VehicleServiceFramework::release_workers() {
  std::lock_guard lifecycle_lock(lifecycle_mutex_);
  {
    std::lock_guard lock(mutex_);
    if (!started_ || stopping_ || !workers_paused_ ||
        ready_worker_count_ != workers_.size() ||
       (release_aware_policy(options_.policy) &&
         (options_.release_forecasts.empty() || !release_forecast_index_ready_))) {
      return false;
    }
    invalidate_mts_temporal_locked();
    workers_paused_ = false;
  }
  queue_changed_.notify_all();
  return true;
}

bool VehicleServiceFramework::configure_release_forecasts(
    std::vector<ReleaseForecast> forecasts) {
  return configure_release_forecasts(std::move(forecasts), {});
}

bool VehicleServiceFramework::configure_release_forecasts(
    std::vector<ReleaseForecast> forecasts,
    std::vector<PeriodicForecastDescriptor> descriptors) {
  std::lock_guard lifecycle_lock(lifecycle_mutex_);
  std::lock_guard lock(mutex_);
  if (!started_ || stopping_ || !queue_.empty() || active_workers_ != 0 ||
      !workers_paused_ || forecasts.empty() ||
      !options_.release_forecasts.empty()) {
    return false;
  }
  auto candidate = options_;
  candidate.release_forecasts = forecasts;
  if (!valid_release_aware_options(candidate)) return false;
  options_.release_forecasts = std::move(forecasts);
  options_.periodic_forecast_descriptors = std::move(descriptors);
  initialize_release_forecasts();
  return true;
}

DispatchResult VehicleServiceFramework::dispatch(
    const std::string_view service_id, RuntimeRequest request) {
  if (release_aware_policy(options_.policy)) {
    if (options_.policy == SchedulingPolicy::Pcas) {
      std::lock_guard lock(mutex_);
      invalidate_mts_temporal_locked();
      if (started_ && !stopping_ && !workers_paused_) {
        invalidate_pcas_acceleration_locked(AccelerationException::Mismatch);
      }
    }
    return DispatchResult::InvalidRequest;
  }
  std::lock_guard lock(mutex_);
  invalidate_mts_temporal_locked();
  if (!started_ || stopping_ || workers_paused_) {
    return DispatchResult::NotRunning;
  }
  const auto now_ns = current_time_ns();
  if (now_ns == 0) {
    invalidate_clock_locked();
    return DispatchResult::NotRunning;
  }
  if (!valid_request(request, now_ns)) return DispatchResult::InvalidRequest;
  DispatchResult result;
  try {
    result = dispatch_locked(service_id, std::move(request), now_ns);
  } catch (const std::bad_alloc&) {
    if (!queue_.empty()) queue_changed_.notify_all();
    return DispatchResult::AllocationFailure;
  } catch (...) {
    if (!queue_.empty()) queue_changed_.notify_all();
    throw;
  }
  if (result == DispatchResult::Accepted) queue_changed_.notify_one();
  else if (result == DispatchResult::AllocationFailure && !queue_.empty()) queue_changed_.notify_all();
  return result;
}

std::vector<DispatchResult>
VehicleServiceFramework::dispatch_same_release_batch(
    std::vector<BatchDispatchItem> items) {
  if (items.empty()) return {};
  const auto scheduled_release_ns = items.front().request.release.release_ns;
  if (std::any_of(items.begin(), items.end(), [&](const auto& item) {
        return item.request.release.release_ns != scheduled_release_ns;
       })) {
    std::lock_guard lock(mutex_);
    invalidate_mts_temporal_locked();
    if (started_ && !stopping_ && !workers_paused_ &&
        options_.policy == SchedulingPolicy::Pcas) {
      invalidate_pcas_acceleration_locked(AccelerationException::Mismatch);
    }
    return std::vector<DispatchResult>(items.size(),
                                       DispatchResult::InvalidRequest);
  }
  std::vector<DispatchResult> results;
  results.reserve(items.size());
  std::lock_guard lock(mutex_);
  struct BatchNotifyGuard {
    std::condition_variable& changed;
    bool needed{false};
    ~BatchNotifyGuard() { if (needed) changed.notify_all(); }
  } notification{queue_changed_};
  invalidate_mts_temporal_locked();
  if (!started_ || stopping_ || workers_paused_) {
    return std::vector<DispatchResult>(items.size(), DispatchResult::NotRunning);
  }
  const auto now_ns = current_time_ns();
  if (now_ns == 0) {
    invalidate_clock_locked();
    return std::vector<DispatchResult>(items.size(), DispatchResult::NotRunning);
  }
  for (std::size_t index = 0; index < items.size(); ++index) {
    auto& item = items[index];
    const auto forecast = release_forecasts_by_index_.find(
        item.request.forecast_index);
    const bool cost_matches =
        options_.policy == SchedulingPolicy::FixedLookaheadGuard ||
        (forecast != release_forecasts_by_index_.end() &&
         forecast->second.estimated_cost_ns == item.request.estimated_cost_ns);
    const bool matches_forecast =
        forecast != release_forecasts_by_index_.end() &&
        same_job_id(forecast->second.id, item.request.release.id) &&
        forecast->second.release_ns == item.request.release.release_ns &&
        forecast->second.deadline_ns == item.request.release.deadline_ns &&
        cost_matches;
    const bool request_valid = valid_request(item.request, now_ns);
    if (options_.policy == SchedulingPolicy::Pcas && (!request_valid || !matches_forecast)) {
      invalidate_pcas_acceleration_locked(AccelerationException::Mismatch);
    }
    if (!request_valid ||
        (release_aware_policy(options_.policy) && !matches_forecast)) {
      results.push_back(DispatchResult::InvalidRequest);
      continue;
    }
    std::optional<std::size_t> observed_position;
    bool previously_observed = false;
    if (options_.policy == SchedulingPolicy::Pcas && !forecast_actual_observed_.empty()) {
      const auto position = release_forecast_positions_.find(item.request.forecast_index);
      if (position != release_forecast_positions_.end()) {
        observed_position = position->second;
        previously_observed = forecast_actual_observed_[position->second];
        forecast_actual_observed_[position->second] = true;
      }
    }
    if (options_.policy == SchedulingPolicy::Pcas &&
        item.request.actual_release_ns - item.request.release.release_ns >
            options_.pcas->release_aware.release_jitter_ns) {
      invalidate_pcas_acceleration_locked(AccelerationException::Jitter);
    }
    DispatchResult result;
    try {
      result = dispatch_locked(item.service_id, std::move(item.request), now_ns);
    } catch (const std::bad_alloc&) {
      result = DispatchResult::AllocationFailure;
    } catch (...) {
      if (observed_position) forecast_actual_observed_[*observed_position] = previously_observed;
      if (!queue_.empty()) notification.needed = true;
      throw;
    }
    if (result == DispatchResult::Accepted) notification.needed = true;
    results.push_back(result);
    if (result == DispatchResult::AllocationFailure) {
      if (!queue_.empty()) notification.needed = true;
      if (observed_position) forecast_actual_observed_[*observed_position] = previously_observed;
      for (std::size_t remaining = index + 1; remaining < items.size(); ++remaining) {
        results.push_back(DispatchResult::NotAttempted);
      }
      break;
    }
  }
  return results;
}

DispatchResult VehicleServiceFramework::dispatch_locked(
    const std::string_view service_id, RuntimeRequest request,
    const std::uint64_t now_ns) {
  if (!started_ || stopping_) return DispatchResult::NotRunning;
  invalidate_mts_temporal_locked();
  const auto service = services_.find(std::string(service_id));
  if (service == services_.end()) return DispatchResult::UnknownService;
  const auto job_key = std::make_tuple(request.release.id.run_id,
                                       request.release.id.task_id,
                                       request.release.id.sequence);
  if (seen_job_ids_.find(job_key) != seen_job_ids_.end()) {
    record_trace(request.release.id, TraceStage::DuplicateJob,
                 std::nullopt, std::nullopt, now_ns);
    return DispatchResult::DuplicateJob;
  }
  if (seen_job_ids_.size() >= seen_job_capacity_) {
    record_trace(request.release.id, TraceStage::CapacityReached,
                 std::nullopt, std::nullopt, now_ns);
    ++counts_.capacity_reached;
    return DispatchResult::CapacityReached;
  }
  const auto inserted = seen_job_ids_.insert(job_key);
  bool queued = false;
  bool terminal = false;
  const auto rollback = [&]() noexcept {
    if (queued) queue_.pop_back();
    if (terminal) terminal_outcomes_.pop_back();
    seen_job_ids_.erase(inserted.first);
  };
  try {
  if (request.release.ttl_expiry_ns.has_value() &&
      now_ns >= *request.release.ttl_expiry_ns) {
    record_terminal(zonalsdv::common::TerminalOutcome{
        request.release.id, zonalsdv::common::TerminalStatus::Expired,
        zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
        now_ns, std::nullopt, std::nullopt});
    terminal = true;
    record_trace(request.release.id, TraceStage::ExpiredBeforeWork,
                 std::nullopt, std::nullopt, now_ns);
    if (release_aware_policy(options_.policy)) {
      observe_forecast_locked(request.forecast_index);
    }
    ++counts_.released;
    ++counts_.expired_before_work;
    ++counts_.deadline_miss_count;
    return DispatchResult::Expired;
  }
  expire_queued_locked(now_ns);
  if (queue_.size() >= options_.queue_capacity) {
    record_terminal(zonalsdv::common::TerminalOutcome{
        request.release.id, zonalsdv::common::TerminalStatus::Dropped,
        zonalsdv::common::TerminalReason::QueueFull,
        now_ns, std::nullopt, std::nullopt});
    terminal = true;
    record_trace(request.release.id, TraceStage::QueueFull,
                 std::nullopt, std::nullopt, now_ns);
    if (release_aware_policy(options_.policy)) {
      observe_forecast_locked(request.forecast_index);
    }
    ++counts_.released;
    ++counts_.queue_full;
    ++counts_.dropped;
    ++counts_.deadline_miss_count;
    return DispatchResult::QueueFull;
  }
  const auto enqueue_order = next_enqueue_order_;
  const auto forecast = release_forecasts_by_index_.find(request.forecast_index);
  const bool timestamp_trusted = forecast != release_forecasts_by_index_.end() &&
      request_timestamp_trusted_locked(request, forecast->second);
  queue_.push_back(
      QueuedRequest{std::move(request), service->second, enqueue_order, timestamp_trusted});
  queued = true;
  record_trace(queue_.back().request.release.id, TraceStage::Enqueued,
               enqueue_order, std::nullopt, now_ns);
  if (release_aware_policy(options_.policy)) {
    observe_forecast_locked(queue_.back().request.forecast_index);
  }
  ++next_enqueue_order_;
  ++counts_.released;
  return DispatchResult::Accepted;
  } catch (const std::bad_alloc&) {
    rollback();
    return DispatchResult::AllocationFailure;
  } catch (...) {
    rollback();
    throw;
  }
}

void VehicleServiceFramework::expire_queued_locked(
    const std::uint64_t now_ns) {
  for (auto current = queue_.begin(); current != queue_.end();) {
    const auto ttl = current->request.release.ttl_expiry_ns;
    if (!ttl.has_value() || now_ns < *ttl) {
      ++current;
      continue;
    }
    const auto id = current->request.release.id;
    const auto enqueue_order = current->enqueue_order;
    record_terminal(zonalsdv::common::TerminalOutcome{
        id, zonalsdv::common::TerminalStatus::Expired,
        zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
        now_ns, std::nullopt, std::nullopt});
    if (release_aware_policy(options_.policy)) {
      observe_forecast_locked(current->request.forecast_index);
    }
    invalidate_mts_temporal_locked();
    current = queue_.erase(current);
    ++counts_.expired_before_work;
    ++counts_.deadline_miss_count;
    record_trace(id, TraceStage::ExpiredBeforeWork, enqueue_order,
                 std::nullopt, now_ns);
  }
}

}
