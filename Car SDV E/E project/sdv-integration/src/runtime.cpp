#include "sdv/runtime.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <utility>

namespace zonalsdv::sdv {
namespace {

std::uint64_t monotonic_now_ns() {
  const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

bool valid_request(const RuntimeRequest& request) {
  const auto& release = request.release;
  return zonalsdv::common::is_valid_run_id(release.id.run_id) &&
         !release.id.task_id.empty() && release.deadline_ns > release.release_ns &&
         request.actual_release_ns >= release.release_ns &&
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
  std::lock_guard lock(mutex_);
  if (started_ || stopping_ || options_.worker_count == 0 ||
      options_.worker_count > max_worker_count || options_.queue_capacity == 0 ||
      options_.queue_capacity > max_queue_capacity ||
      options_.trace_capacity > max_trace_capacity) {
    return false;
  }
  started_ = true;
  workers_.reserve(options_.worker_count);
  for (std::size_t index = 0; index < options_.worker_count; ++index) {
    workers_.emplace_back([this] { worker_loop(); });
  }
  return true;
}

DispatchResult VehicleServiceFramework::dispatch(
    const std::string_view service_id, RuntimeRequest request) {
  if (!valid_request(request)) return DispatchResult::InvalidRequest;

  std::lock_guard lock(mutex_);
  if (!started_ || stopping_) return DispatchResult::NotRunning;
  const auto service = services_.find(std::string(service_id));
  if (service == services_.end()) return DispatchResult::UnknownService;
  if (request.release.ttl_expiry_ns.has_value() &&
      request.actual_release_ns >= *request.release.ttl_expiry_ns) {
    ++counts_.expired_before_work;
    ++counts_.deadline_miss_count;
    record_trace(request.release.id, TraceStage::ExpiredBeforeWork);
    return DispatchResult::Expired;
  }
  if (queue_.size() >= options_.queue_capacity) {
    ++counts_.queue_full;
    ++counts_.deadline_miss_count;
    record_trace(request.release.id, TraceStage::QueueFull);
    return DispatchResult::QueueFull;
  }

  queue_.push_back(QueuedRequest{std::move(request), service->second,
                                 next_enqueue_order_++});
  record_trace(queue_.back().request.release.id, TraceStage::Enqueued);
  queue_changed_.notify_one();
  return DispatchResult::Accepted;
}

bool VehicleServiceFramework::wait_idle(const std::chrono::milliseconds timeout) {
  std::unique_lock lock(mutex_);
  return became_idle_.wait_for(lock, timeout,
                               [this] { return queue_.empty() && active_workers_ == 0; });
}

void VehicleServiceFramework::stop() {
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
}

RuntimeCounts VehicleServiceFramework::counts() const {
  std::lock_guard lock(mutex_);
  return counts_;
}

std::size_t VehicleServiceFramework::queue_depth() const {
  std::lock_guard lock(mutex_);
  return queue_.size();
}

std::vector<TraceEvent> VehicleServiceFramework::trace_snapshot() const {
  std::lock_guard lock(mutex_);
  return trace_;
}

bool VehicleServiceFramework::precedes(const QueuedRequest& left,
                                       const QueuedRequest& right) const {
  switch (options_.policy) {
    case SchedulingPolicy::Fifo:
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::StaticPriority:
      if (left.request.priority != right.request.priority) {
        return left.request.priority > right.request.priority;
      }
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::EarliestDeadlineFirst:
      if (left.request.release.deadline_ns != right.request.release.deadline_ns) {
        return left.request.release.deadline_ns < right.request.release.deadline_ns;
      }
      return left.enqueue_order < right.enqueue_order;
  }
  return left.enqueue_order < right.enqueue_order;
}

std::vector<VehicleServiceFramework::QueuedRequest>::iterator
VehicleServiceFramework::next_request() {
  auto selected = queue_.begin();
  for (auto current = std::next(queue_.begin()); current != queue_.end(); ++current) {
    if (precedes(*current, *selected)) selected = current;
  }
  return selected;
}

void VehicleServiceFramework::record_trace(const zonalsdv::common::JobId& id,
                                           const TraceStage stage) {
  if (!options_.tracing_enabled) return;
  if (trace_.size() >= options_.trace_capacity) {
    ++counts_.trace_dropped;
    return;
  }
  trace_.push_back(TraceEvent{id, stage, monotonic_now_ns()});
}

void VehicleServiceFramework::worker_loop() {
  for (;;) {
    QueuedRequest queued;
    {
      std::unique_lock lock(mutex_);
      queue_changed_.wait(lock,
                          [this] { return stopping_ || !queue_.empty(); });
      if (queue_.empty() && stopping_) return;

      const auto selected = next_request();
      queued = std::move(*selected);
      queue_.erase(selected);
      ++active_workers_;

      if (queued.request.release.ttl_expiry_ns.has_value() &&
          monotonic_now_ns() >= *queued.request.release.ttl_expiry_ns) {
        --active_workers_;
        ++counts_.expired_before_work;
        ++counts_.deadline_miss_count;
        record_trace(queued.request.release.id, TraceStage::ExpiredBeforeWork);
        if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
        continue;
      }
      record_trace(queued.request.release.id, TraceStage::Started);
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
        ++counts_.deadline_miss_count;
        record_trace(queued.request.release.id, TraceStage::HandlerFailed);
      } else if (queued.request.release.ttl_expiry_ns.has_value() &&
                 completed_ns >= *queued.request.release.ttl_expiry_ns) {
        ++counts_.expired_after_work;
        ++counts_.deadline_miss_count;
        record_trace(queued.request.release.id, TraceStage::ExpiredAfterWork);
      } else if (completed_ns <= queued.request.release.deadline_ns) {
        ++counts_.completed_on_time;
        record_trace(queued.request.release.id, TraceStage::CompletedOnTime);
      } else {
        ++counts_.late;
        ++counts_.deadline_miss_count;
        record_trace(queued.request.release.id, TraceStage::Late);
      }
      if (queue_.empty() && active_workers_ == 0) became_idle_.notify_all();
    }
  }
}

std::uint64_t deterministic_cpu_work(const std::uint64_t iterations,
                                    const std::uint64_t seed) noexcept {
  auto value = seed == 0 ? std::uint64_t{1} : seed;
  for (std::uint64_t index = 0; index < iterations; ++index) {
    value ^= value >> 12;
    value ^= value << 25;
    value ^= value >> 27;
    value *= 2'685'821'657'736'338'717ULL;
  }
  return value;
}

}
