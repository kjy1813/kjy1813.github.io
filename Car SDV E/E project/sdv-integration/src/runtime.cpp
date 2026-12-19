#include "sdv/runtime.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace zonalsdv::sdv {
namespace {

thread_local const VehicleServiceFramework* active_worker_runtime = nullptr;

bool valid_request(const RuntimeRequest& request) {
  const auto& release = request.release;
  const auto now_ns = monotonic_now_ns();
  return zonalsdv::common::is_valid_run_id(release.id.run_id) &&
         !release.id.task_id.empty() && release.deadline_ns > release.release_ns &&
         request.actual_release_ns >= release.release_ns &&
         now_ns != 0 && request.actual_release_ns <= now_ns &&
         (!release.ttl_expiry_ns.has_value() ||
          *release.ttl_expiry_ns > release.release_ns);
}

}

VehicleServiceFramework::VehicleServiceFramework(RuntimeOptions options)
    : options_(options) {}

VehicleServiceFramework::~VehicleServiceFramework() { stop(); }

bool VehicleServiceFramework::register_service(std::string service_id,
                                               ServiceHandler handler) {
  if (service_id.empty() || !handler) return false;
  std::lock_guard lock(mutex_);
  if (started_ || stopping_) return false;
  return services_.emplace(std::move(service_id), std::move(handler)).second;
}

bool VehicleServiceFramework::start() {
  std::lock_guard lifecycle_lock(lifecycle_mutex_);
  std::unique_lock lock(mutex_);
  if (started_ || stopping_ || !queue_.empty() || active_workers_ != 0 ||
      !workers_.empty() || options_.worker_count == 0 ||
      options_.worker_count > max_worker_count || options_.queue_capacity == 0 ||
      options_.queue_capacity > max_queue_capacity ||
      options_.trace_capacity > max_trace_capacity) {
    return false;
  }
  started_ = true;
  stopping_ = false;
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
    return false;
  }
  return true;
}

DispatchResult VehicleServiceFramework::dispatch(
    const std::string_view service_id, RuntimeRequest request) {
  if (!valid_request(request)) return DispatchResult::InvalidRequest;

  std::lock_guard lock(mutex_);
  const auto result = dispatch_locked(service_id, std::move(request));
  if (result == DispatchResult::Accepted) queue_changed_.notify_one();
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
    return std::vector<DispatchResult>(items.size(),
                                       DispatchResult::InvalidRequest);
  }

  std::vector<DispatchResult> results;
  results.reserve(items.size());
  bool accepted = false;
  std::lock_guard lock(mutex_);
  for (auto& item : items) {
    if (!valid_request(item.request)) {
      results.push_back(DispatchResult::InvalidRequest);
      continue;
    }
    const auto result =
        dispatch_locked(item.service_id, std::move(item.request));
    results.push_back(result);
    accepted = accepted || result == DispatchResult::Accepted;
  }
  if (accepted) queue_changed_.notify_all();
  return results;
}

DispatchResult VehicleServiceFramework::dispatch_locked(
    const std::string_view service_id, RuntimeRequest request) {
  if (!started_ || stopping_) return DispatchResult::NotRunning;
  const auto service = services_.find(std::string(service_id));
  if (service == services_.end()) return DispatchResult::UnknownService;
  const auto job_key = std::make_tuple(request.release.id.run_id,
                                       request.release.id.task_id,
                                       request.release.id.sequence);
  if (seen_job_ids_.find(job_key) != seen_job_ids_.end()) {
    record_trace(request.release.id, TraceStage::DuplicateJob);
    return DispatchResult::DuplicateJob;
  }
  if (seen_job_ids_.size() >= zonalsdv::common::max_generated_releases) {
    ++counts_.capacity_reached;
    record_trace(request.release.id, TraceStage::CapacityReached);
    return DispatchResult::CapacityReached;
  }
  seen_job_ids_.insert(job_key);
  ++counts_.released;
  if (request.release.ttl_expiry_ns.has_value() &&
      request.actual_release_ns >= *request.release.ttl_expiry_ns) {
    ++counts_.expired_before_work;
    ++counts_.deadline_miss_count;
    record_terminal(zonalsdv::common::TerminalOutcome{
        request.release.id, zonalsdv::common::TerminalStatus::Expired,
        zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
        request.actual_release_ns, std::nullopt, std::nullopt});
    record_trace(request.release.id, TraceStage::ExpiredBeforeWork);
    return DispatchResult::Expired;
  }
  if (queue_.size() >= options_.queue_capacity) {
    ++counts_.queue_full;
    ++counts_.dropped;
    ++counts_.deadline_miss_count;
    record_terminal(zonalsdv::common::TerminalOutcome{
        request.release.id, zonalsdv::common::TerminalStatus::Dropped,
        zonalsdv::common::TerminalReason::QueueFull,
        monotonic_now_ns(), std::nullopt, std::nullopt});
    record_trace(request.release.id, TraceStage::QueueFull);
    return DispatchResult::QueueFull;
  }

  const auto enqueue_order = next_enqueue_order_++;
  queue_.push_back(
      QueuedRequest{std::move(request), service->second, enqueue_order});
  record_trace(queue_.back().request.release.id, TraceStage::Enqueued,
               enqueue_order);
  return DispatchResult::Accepted;
}

bool VehicleServiceFramework::wait_idle(const std::chrono::milliseconds timeout) {
  std::unique_lock lock(mutex_);
  return became_idle_.wait_for(lock, timeout,
                               [this] { return queue_.empty() && active_workers_ == 0; });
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
}

void VehicleServiceFramework::worker_loop(const std::size_t worker_index) {
  active_worker_runtime = this;
  for (;;) {
    QueuedRequest queued;
    {
      std::unique_lock lock(mutex_);
      queue_changed_.wait(lock,
                          [this] { return stopping_ || !queue_.empty(); });
      if (queue_.empty() && stopping_) {
        active_worker_runtime = nullptr;
        return;
      }

      const auto selected = next_request();
      queued = std::move(*selected);
      queue_.erase(selected);
      ++active_workers_;
      record_trace(queued.request.release.id, TraceStage::Dequeued,
                   queued.enqueue_order, worker_index);

      if (queued.request.release.ttl_expiry_ns.has_value() &&
          monotonic_now_ns() >= *queued.request.release.ttl_expiry_ns) {
        --active_workers_;
        ++counts_.expired_before_work;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Expired,
            zonalsdv::common::TerminalReason::TtlExpiredBeforeWork,
            monotonic_now_ns(), std::nullopt, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::ExpiredBeforeWork,
                     queued.enqueue_order, worker_index);
        if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
        continue;
      }
      record_trace(queued.request.release.id, TraceStage::Started,
                   queued.enqueue_order, worker_index);
    }

    bool handler_succeeded = true;
    try {
      queued.handler(queued.request);
    } catch (...) {
      handler_succeeded = false;
    }
    const auto completed_ns = monotonic_now_ns();

    {
      std::lock_guard lock(mutex_);
      --active_workers_;
      if (!handler_succeeded) {
        ++counts_.handler_failures;
        ++counts_.dropped;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Dropped,
            zonalsdv::common::TerminalReason::HandlerFailed,
            completed_ns, std::nullopt, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::HandlerFailed,
                     queued.enqueue_order, worker_index);
      } else if (queued.request.release.ttl_expiry_ns.has_value() &&
                 completed_ns >= *queued.request.release.ttl_expiry_ns) {
        ++counts_.expired_after_work;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Expired,
            zonalsdv::common::TerminalReason::TtlExpiredAfterWork,
            completed_ns, completed_ns, std::nullopt});
        record_trace(queued.request.release.id, TraceStage::ExpiredAfterWork,
                     queued.enqueue_order, worker_index);
      } else if (completed_ns <= queued.request.release.deadline_ns) {
        ++counts_.completed_on_time;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id,
            zonalsdv::common::TerminalStatus::CompletedOnTime, std::nullopt,
            completed_ns, completed_ns, completed_ns});
        record_trace(queued.request.release.id, TraceStage::CompletedOnTime,
                     queued.enqueue_order, worker_index);
      } else {
        ++counts_.late;
        ++counts_.deadline_miss_count;
        record_terminal(zonalsdv::common::TerminalOutcome{
            queued.request.release.id, zonalsdv::common::TerminalStatus::Late,
            std::nullopt, completed_ns, completed_ns, completed_ns});
        record_trace(queued.request.release.id, TraceStage::Late,
                     queued.enqueue_order, worker_index);
      }
      if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
    }
  }
}

}
