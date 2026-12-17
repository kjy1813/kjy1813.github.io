#pragma once

#include "cp02/workload.hpp"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace zonalsdv::sdv {

enum class SchedulingPolicy {
  Fifo,
  StaticPriority,
  EarliestDeadlineFirst,
};

enum class DispatchResult {
  Accepted,
  QueueFull,
  UnknownService,
  InvalidRequest,
  DuplicateJob,
  CapacityReached,
  Expired,
  NotRunning,
};

enum class TraceStage {
  Enqueued,
  Dequeued,
  QueueFull,
  DuplicateJob,
  CapacityReached,
  Started,
  CompletedOnTime,
  Late,
  ExpiredBeforeWork,
  ExpiredAfterWork,
  HandlerFailed,
};

inline constexpr std::size_t max_worker_count = 64;
inline constexpr std::size_t max_queue_capacity = 100'000;
inline constexpr std::size_t max_trace_capacity = 100'000;

[[nodiscard]] std::uint64_t monotonic_now_ns() noexcept;

struct RuntimeRequest {
  zonalsdv::common::JobRelease release;
  std::uint64_t actual_release_ns;
  std::int32_t priority;
};

struct BatchDispatchItem {
  std::string service_id;
  RuntimeRequest request;
};

struct RuntimeOptions {
  std::size_t worker_count{1};
  std::size_t queue_capacity{1};
  SchedulingPolicy policy{SchedulingPolicy::Fifo};
  bool tracing_enabled{false};
  std::size_t trace_capacity{4096};
};

struct TraceEvent {
  zonalsdv::common::JobId id;
  TraceStage stage;
  std::uint64_t timestamp_ns;
  std::optional<std::uint64_t> thread_cpu_timestamp_ns;
  std::uint64_t event_sequence;
  std::optional<std::uint64_t> enqueue_order;
  std::optional<std::size_t> worker_index;
  std::size_t queue_depth;
  std::size_t active_workers;
};

struct RuntimeCounts {
  std::size_t released{0};
  std::size_t completed_on_time{0};
  std::size_t late{0};
  std::size_t dropped{0};
  std::size_t queue_full{0};
  std::size_t expired_before_work{0};
  std::size_t expired_after_work{0};
  std::size_t unfinished_after_drain{0};
  std::size_t capacity_reached{0};
  std::size_t handler_failures{0};
  std::size_t deadline_miss_count{0};
  std::size_t trace_dropped{0};
};

using ServiceHandler = std::function<void(const RuntimeRequest&)>;

class VehicleServiceFramework {
 public:
  explicit VehicleServiceFramework(RuntimeOptions options);
  ~VehicleServiceFramework();

  VehicleServiceFramework(const VehicleServiceFramework&) = delete;
  VehicleServiceFramework& operator=(const VehicleServiceFramework&) = delete;

  [[nodiscard]] bool register_service(std::string service_id,
                                      ServiceHandler handler);
  [[nodiscard]] bool start();
  [[nodiscard]] DispatchResult dispatch(std::string_view service_id,
                                        RuntimeRequest request);
  [[nodiscard]] std::vector<DispatchResult> dispatch_same_release_batch(
      std::vector<BatchDispatchItem> items);
  [[nodiscard]] bool wait_idle(std::chrono::milliseconds timeout);
  void stop();

  [[nodiscard]] RuntimeCounts counts() const;
  [[nodiscard]] std::vector<zonalsdv::common::TerminalOutcome>
  terminal_outcomes() const;
  [[nodiscard]] std::size_t queue_depth() const;
  [[nodiscard]] std::vector<TraceEvent> trace_snapshot() const;

 private:
  struct QueuedRequest {
    RuntimeRequest request;
    ServiceHandler handler;
    std::uint64_t enqueue_order;
  };

  [[nodiscard]] bool precedes(const QueuedRequest& left,
                              const QueuedRequest& right) const;
  [[nodiscard]] std::vector<QueuedRequest>::iterator next_request();
  [[nodiscard]] DispatchResult dispatch_locked(std::string_view service_id,
                                               RuntimeRequest request);
  void record_trace(const zonalsdv::common::JobId& id, TraceStage stage,
                    std::optional<std::uint64_t> enqueue_order = std::nullopt,
                    std::optional<std::size_t> worker_index = std::nullopt);
  void record_terminal(zonalsdv::common::TerminalOutcome outcome);
  void worker_loop(std::size_t worker_index);

  RuntimeOptions options_;
  std::mutex lifecycle_mutex_;
  mutable std::mutex mutex_;
  std::condition_variable queue_changed_;
  std::condition_variable became_idle_;
  std::unordered_map<std::string, ServiceHandler> services_;
  std::vector<QueuedRequest> queue_;
  std::vector<std::thread> workers_;
  std::set<std::tuple<std::string, std::string, std::uint64_t>> seen_job_ids_;
  std::vector<zonalsdv::common::TerminalOutcome> terminal_outcomes_;
  std::vector<TraceEvent> trace_;
  RuntimeCounts counts_;
  std::uint64_t next_enqueue_order_{0};
  std::uint64_t next_trace_event_sequence_{0};
  std::size_t active_workers_{0};
  bool started_{false};
  bool stopping_{false};
};

[[nodiscard]] std::uint64_t deterministic_cpu_work(std::uint64_t iterations,
                                                   std::uint64_t seed) noexcept;

}
