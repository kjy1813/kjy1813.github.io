#pragma once

#include "cp02/workload.hpp"
#include "sdv/freshness.hpp"
#include "sdv/timestamp_capability.hpp"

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
#include <unordered_set>
#include <vector>

namespace zonalsdv::sdv {

enum class SchedulingPolicy {
  Fifo,
  StaticPriority,
  EarliestDeadlineFirst,
  FixedLookaheadGuard,
  ReleaseAwareEdf,
  ReleaseAwareCostSlack,
  Pcas,
};

enum class MtsEqLevel { Reference, Static, Incremental, CertifiedBoundary };

enum class DispatchResult {
  Accepted,
  QueueFull,
  UnknownService,
  InvalidRequest,
  DuplicateJob,
  CapacityReached,
  Expired,
  NotRunning,
  AllocationFailure,
  NotAttempted,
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
  ResultFreshnessStale,
  ResultFreshnessUnknown,
  HandlerFailed,
};

enum class DispatchTelemetryOutcome {
  Selected,
  Wait,
  NoReadyIdle,
};

enum class DispatchWakeReason {
  NotApplicable,
  RequestedDeadline,
  NotifiedOrSpurious,
  Admission,
  Stopping,
  ClockUnavailable,
};

enum class PcasAction {
  NotApplicable,
  EdfFastPath,
  Alternative,
  Wait,
  FallbackEdf,
  ForcedDefer,
  WaitSuppressed,
};

enum class PcasFallbackReason {
  None,
  MissingForecast,
  LowConfidenceCost,
  ForecastStale,
  BudgetExhausted,
  ConstraintUncertain,
  ForecastUncertain,
  CounterfactualDisabled,
  RiskGateDisabled,
  AlternativeDisabled,
  WaitDisabled,
};

enum class PolicyIntervention {
  None,
  PcasNoCounterfactual,
  PcasNoRiskGate,
  PcasNoAlternative,
  PcasNoWait,
  FixedGuardSuppressWait,
};

inline constexpr std::size_t max_worker_count = 64;
inline constexpr std::size_t max_queue_capacity = 100'000;
inline constexpr std::size_t max_trace_capacity = 100'000;
inline constexpr std::size_t max_release_forecast_count = 100'000;
inline constexpr std::uint64_t max_release_aware_interval_ns =
    3'600'000'000'000ULL;

[[nodiscard]] std::uint64_t monotonic_now_ns() noexcept;
[[nodiscard]] std::optional<std::uint64_t> thread_cpu_now_ns() noexcept;

struct RuntimeRequest {
  zonalsdv::common::JobRelease release;
  std::uint64_t actual_release_ns;
  std::int32_t priority;
  std::uint64_t estimated_cost_ns{0};
  std::uint64_t forecast_index{0};
  std::optional<ResultFreshnessSpec> result_freshness{};
  std::shared_ptr<const TimestampCapability> timestamp_capability{};
};

struct ReleaseAwareOptions {
  std::uint64_t lookahead_ns;
  std::uint64_t release_jitter_ns;
  std::uint64_t guard_ns;
  std::uint64_t max_defer_ns;
};

struct PcasOptions {
  ReleaseAwareOptions release_aware;
  std::size_t counterfactual_budget{3};
  std::uint64_t forecast_stale_after_ns{0};
  std::uint16_t minimum_confidence_milli{1000};
  PolicyIntervention intervention{PolicyIntervention::None};
  std::uint64_t prediction_step_budget{10'000};
  bool work_diagnostics{false};
};

struct PcasWorkDiagnostics {
  bool recorded{false};
  std::uint64_t forecast_visits{0};
  std::uint64_t forecast_charged{0};
  std::uint64_t alternative_attempts{0};
  std::uint64_t baseline_entries{0};
  std::uint64_t baseline_completions{0};
  std::uint64_t alternative_entries{0};
  std::uint64_t alternative_completions{0};
  std::uint64_t wait_entries{0};
  std::uint64_t wait_completions{0};
};

struct ReleaseForecast {
  std::uint64_t release_ns;
  std::uint64_t deadline_ns;
  std::uint64_t estimated_cost_ns;
  std::uint64_t forecast_index{0};
  zonalsdv::common::JobId id{};
  std::optional<std::uint64_t> observed_at_ns{};
  std::optional<std::uint16_t> confidence_milli{};
  std::shared_ptr<const TimestampCapability> timestamp_capability{};
};

struct PeriodicForecastDescriptor {
  std::string task_id;
  std::string run_id;
  std::uint64_t first_release_ns;
  std::uint64_t period_ns;
  std::uint64_t relative_deadline_ns;
  std::uint64_t burst_size;
  std::uint64_t count;
  std::uint64_t estimated_cost_ns;
};

struct DispatchCandidate {
  std::uint64_t release_ns;
  std::uint64_t deadline_ns;
  std::uint64_t estimated_cost_ns;
  std::uint64_t enqueue_order;
  std::uint64_t deferred_since_ns;
  std::uint64_t forecast_index{0};
};

struct DispatchDecision {
  std::optional<std::size_t> selected_index;
  std::optional<std::uint64_t> wake_ns;
  std::size_t forecasts_examined{0};
  PcasAction pcas_action{PcasAction::NotApplicable};
  PcasFallbackReason pcas_fallback_reason{PcasFallbackReason::None};
  std::size_t pcas_candidates_evaluated{0};
  std::uint64_t pcas_baseline_loss_ns{0};
  std::uint64_t pcas_selected_loss_ns{0};
  std::optional<std::uint64_t> pcas_execute_loss_ns{std::nullopt};
  std::optional<std::uint64_t> pcas_alternative_loss_ns{std::nullopt};
  std::optional<std::uint64_t> pcas_wait_loss_ns{std::nullopt};
  std::uint64_t pcas_prediction_steps{0};
  std::uint64_t pcas_prediction_step_budget{0};
  PcasWorkDiagnostics pcas_work{};
};

[[nodiscard]] DispatchDecision select_release_aware(
    SchedulingPolicy policy, std::uint64_t now_ns,
    const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts,
    const ReleaseAwareOptions& options,
    PolicyIntervention intervention = PolicyIntervention::None);

[[nodiscard]] DispatchDecision select_pcas(
    std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts, const PcasOptions& options);

namespace mts_eq {
namespace replay {
struct TemporalState {
  std::uint64_t now_ns;
  std::uint64_t commit_ns;
  std::uint64_t version;
  std::vector<DispatchCandidate> candidates;
  std::vector<zonalsdv::common::JobId> job_ids;
  std::vector<std::optional<std::uint64_t>> ttls;
  std::vector<ReleaseForecast> forecasts;
  bool forecast_query_complete;
  bool active_forecasts_empty;
  std::optional<std::uint64_t> authority_valid_through_ns;
  PcasOptions options;
};

struct TemporalRegion {
  std::uint64_t valid_from_ns;
  std::uint64_t valid_through_ns;
  std::uint64_t selected_cost_max_ns;
  std::size_t selected_index;
  TemporalState snapshot;
};

[[nodiscard]] std::optional<TemporalRegion> make_temporal_region(const TemporalState& state);
[[nodiscard]] std::optional<DispatchDecision> reuse_temporal_region(
    const TemporalRegion& region, const TemporalState& state);
}
[[nodiscard]] std::optional<DispatchDecision> select_boundary(
    std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
    const std::vector<ReleaseForecast>& forecasts, const PcasOptions& options);
}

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
  std::optional<ReleaseAwareOptions> release_aware;
  std::optional<PcasOptions> pcas;
  PolicyIntervention intervention{PolicyIntervention::None};
  std::vector<ReleaseForecast> release_forecasts;
  std::function<std::uint64_t()> monotonic_clock{monotonic_now_ns};
  std::function<std::optional<std::uint64_t>()> thread_cpu_clock{
      thread_cpu_now_ns};
  bool pcas_forecast_query_cache{false};
  bool pcas_static_periodic_metadata{false};
  std::vector<PeriodicForecastDescriptor> periodic_forecast_descriptors;
  bool pcas_incremental_periodic_index{false};
  bool mts_eq_boundary{false};
  std::optional<MtsEqLevel> mts_eq_level;
  bool mts_eq_auto_recovery{false};
  std::optional<bool> mts_eq_dual_observation;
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
  std::optional<std::uint64_t> decision_started_ns;
  std::optional<std::uint64_t> decision_completed_ns;
};

struct DispatchTelemetryEvent {
  std::uint64_t event_sequence;
  std::size_t worker_index;
  DispatchTelemetryOutcome outcome;
  std::optional<zonalsdv::common::JobId> selected_id;
  std::optional<std::uint64_t> selected_enqueue_order;
  std::optional<std::uint64_t> decision_started_ns;
  std::optional<std::uint64_t> decision_completed_ns;
  std::optional<std::uint64_t> requested_wake_ns;
  std::optional<std::uint64_t> actual_resume_ns;
  DispatchWakeReason wake_reason;
  std::optional<std::uint64_t> idle_started_ns;
  PcasAction pcas_action{PcasAction::NotApplicable};
  PcasFallbackReason pcas_fallback_reason{PcasFallbackReason::None};
  std::size_t pcas_candidates_evaluated{0};
  std::uint64_t pcas_baseline_loss_ns{0};
  std::uint64_t pcas_selected_loss_ns{0};
  std::optional<std::uint64_t> pcas_execute_loss_ns{std::nullopt};
  std::optional<std::uint64_t> pcas_alternative_loss_ns{std::nullopt};
  std::optional<std::uint64_t> pcas_wait_loss_ns{std::nullopt};
  std::uint64_t pcas_prediction_steps{0};
  std::uint64_t pcas_prediction_step_budget{0};
  PcasWorkDiagnostics pcas_work{};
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
  std::size_t result_fresh_valid{0};
  std::size_t result_fresh_stale{0};
  std::size_t result_fresh_unknown{0};
  std::size_t deadline_miss_count{0};
  std::size_t trace_dropped{0};
  std::size_t dispatch_telemetry_dropped{0};
  std::size_t no_ready_idle_telemetry_dropped{0};
  std::size_t dispatch_clock_unavailable{0};
  std::size_t no_ready_idle_clock_unavailable{0};
  bool clock_failed{false};
  std::uint64_t forecast_cache_hits{0};
  std::uint64_t forecast_cache_misses{0};
  std::uint64_t forecast_cache_fallbacks{0};
  std::uint64_t forecast_cache_invalidations{0};
  std::uint64_t forecast_cache_clock_regressions{0};
  std::uint64_t static_metadata_builds{0};
  std::uint64_t static_metadata_queries{0};
  std::uint64_t static_metadata_fallbacks{0};
  std::uint64_t incremental_index_builds{0};
  std::uint64_t incremental_index_queries{0};
  std::uint64_t incremental_index_removals{0};
  std::uint64_t incremental_index_fallbacks{0};
  std::uint64_t incremental_index_regressions{0};
  std::uint64_t static_metadata_values_prepared{0};
  std::uint64_t incremental_index_nodes_prepared{0};
  std::uint64_t optional_metadata_allocation_failures{0};
  std::uint64_t acceleration_exception_transitions{0};
  std::uint64_t acceleration_exception_jitter{0};
  std::uint64_t acceleration_exception_overrun{0};
  std::uint64_t acceleration_exception_metadata{0};
  std::uint64_t acceleration_exception_mismatch{0};
  std::uint64_t acceleration_exception_unobserved{0};
  std::uint64_t acceleration_exception_reference_queries{0};
  std::uint64_t mts_eq_recoveries{0};
  std::uint64_t mts_eq_boundary_hits{0};
  std::uint64_t mts_eq_fast_boundary_hits{0};
  std::uint64_t mts_eq_temporal_builds{0};
  std::uint64_t mts_eq_temporal_uses{0};
  std::uint64_t mts_eq_temporal_reuse_hits{0};
  std::uint64_t mts_eq_temporal_invalidations{0};
  std::uint64_t mts_eq_temporal_commit_checks{0};
  std::uint64_t mts_eq_temporal_commit_reuses{0};
  std::uint64_t mts_eq_temporal_commit_fallbacks{0};
  bool worker_allocation_failed{false};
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
  [[nodiscard]] std::optional<TimestampCapability> issue_timestamp_capability(
      const TimestampOffsets& offsets);
  [[nodiscard]] std::optional<TimestampOrigin> issue_timestamp_origin();
  [[nodiscard]] std::optional<TimestampPlan> issue_timestamp_plan(
      const TimestampOrigin& origin, const TimestampPlanOffsets& offsets,
      const TimestampJobIdentity& job);
  [[nodiscard]] std::optional<TimestampCapability> issue_timestamp_event(const TimestampPlan& plan);
  [[nodiscard]] bool start();
  [[nodiscard]] bool start_paused();
  [[nodiscard]] bool release_workers();
  [[nodiscard]] bool configure_release_forecasts(
      std::vector<ReleaseForecast> forecasts);
  [[nodiscard]] bool configure_release_forecasts(
      std::vector<ReleaseForecast> forecasts,
      std::vector<PeriodicForecastDescriptor> descriptors);
  [[nodiscard]] DispatchResult dispatch(std::string_view service_id,
                                        RuntimeRequest request);
  [[nodiscard]] std::vector<DispatchResult> dispatch_same_release_batch(
      std::vector<BatchDispatchItem> items);
  [[nodiscard]] bool wait_idle(std::chrono::milliseconds timeout);
  void stop();

  [[nodiscard]] RuntimeCounts counts() const;
  [[nodiscard]] std::vector<zonalsdv::common::TerminalOutcome>
  terminal_outcomes() const;
  [[nodiscard]] std::vector<FreshnessCheck> freshness_checks_snapshot() const;
  [[nodiscard]] std::size_t queue_depth() const;
  [[nodiscard]] std::vector<TraceEvent> trace_snapshot() const;
  [[nodiscard]] std::vector<DispatchTelemetryEvent>
  dispatch_telemetry_snapshot() const;

 private:
  friend struct ForecastIndexTestAccess;
  enum class AccelerationException { Jitter, Overrun, Metadata, Mismatch, Unobserved };
  struct ForecastQueryCache {
    std::size_t position;
    std::uint64_t last_query_ns;
    std::uint64_t valid_through_ns;
  };

  struct QueuedRequest {
    RuntimeRequest request;
    ServiceHandler handler;
    std::uint64_t enqueue_order;
    bool timestamp_trusted{false};
  };

  [[nodiscard]] bool precedes(const QueuedRequest& left,
                              const QueuedRequest& right) const;
  [[nodiscard]] bool start_impl(bool pause_workers);
  [[nodiscard]] DispatchDecision next_dispatch(std::uint64_t now_ns);
  [[nodiscard]] DispatchResult dispatch_locked(std::string_view service_id,
                                               RuntimeRequest request,
                                               std::uint64_t now_ns);
  [[nodiscard]] std::uint64_t current_time_ns() const;
  [[nodiscard]] std::optional<std::uint64_t> sample_thread_cpu_ns() const noexcept;
  void initialize_release_forecasts();
  void initialize_static_forecast_metadata();
  void initialize_forecast_metadata_trust();
  void invalidate_pcas_acceleration_locked(AccelerationException reason);
  void mts_eq_recover_locked(std::uint64_t now_ns);
  void invalidate_mts_temporal_locked();
  [[nodiscard]] std::optional<DispatchDecision> select_mts_temporal_locked(
      std::uint64_t now_ns, const std::vector<DispatchCandidate>& candidates,
      const std::vector<ReleaseForecast>& forecasts);
  [[nodiscard]] bool validate_mts_temporal_commit_locked(std::uint64_t now_ns);
  [[nodiscard]] bool mts_temporal_timestamps_trusted_locked() const;
  [[nodiscard]] bool forecast_timestamp_trusted_locked(const ReleaseForecast& forecast) const;
  [[nodiscard]] bool request_timestamp_trusted_locked(
      const RuntimeRequest& request, const ReleaseForecast& forecast) const;
  [[nodiscard]] std::uint64_t forecast_latest_start(std::size_t position) const;
  void invalidate_clock_locked(std::size_t active_unfinished = 0);
  void invalidate_worker_allocation_locked(std::size_t active_unfinished = 0);
  void expire_queued_locked(std::uint64_t now_ns);
  void observe_forecast_locked(std::uint64_t forecast_index);
  [[nodiscard]] std::optional<ReleaseForecast>
  most_constrained_forecast(std::uint64_t now_ns);
  [[nodiscard]] std::size_t choose_forecast_position(std::size_t left,
                                                     std::size_t right) const;
  void remove_forecast_position(std::size_t position);
  void record_trace(const zonalsdv::common::JobId& id, TraceStage stage,
                     std::optional<std::uint64_t> enqueue_order = std::nullopt,
                     std::optional<std::size_t> worker_index = std::nullopt,
                      std::optional<std::uint64_t> timestamp_ns = std::nullopt,
                      std::optional<std::uint64_t> decision_started_ns = std::nullopt,
                      std::optional<std::uint64_t> decision_completed_ns = std::nullopt,
                      const std::optional<std::uint64_t>*
                          thread_cpu_timestamp_ns = nullptr);
  void record_terminal(zonalsdv::common::TerminalOutcome outcome);
  void record_dispatch_telemetry(DispatchTelemetryEvent event);
  void worker_loop(std::size_t worker_index);

  RuntimeOptions options_;
  TimestampIssuer timestamp_issuer_;
  mutable std::mutex clock_mutex_;
  mutable std::optional<std::uint64_t> clock_watermark_;
  mutable bool clock_sample_failed_{false};
  std::mutex lifecycle_mutex_;
  mutable std::mutex mutex_;
  std::condition_variable queue_changed_;
  std::condition_variable became_idle_;
  std::condition_variable workers_ready_;
  std::unordered_map<std::string, ServiceHandler> services_;
  std::unordered_map<std::uint64_t, ReleaseForecast> release_forecasts_by_index_;
  std::unordered_map<std::uint64_t, std::size_t> release_forecast_positions_;
  std::vector<std::size_t> release_forecast_tree_;
  std::size_t release_forecast_tree_leaves_{0};
  bool release_forecast_index_ready_{false};
  bool reference_setup_failure_injected_{false};
  std::optional<ForecastQueryCache> forecast_query_cache_;
  std::vector<std::uint64_t> static_forecast_latest_start_;
  std::vector<std::set<std::size_t>> incremental_task_positions_;
  std::vector<std::size_t> incremental_position_tasks_;
  std::optional<std::uint64_t> incremental_last_query_ns_;
  std::optional<mts_eq::replay::TemporalRegion> mts_temporal_region_;
  std::optional<std::uint64_t> mts_temporal_last_query_ns_;
  std::uint64_t mts_temporal_version_{1};
  bool mts_temporal_version_exhausted_{false};
  bool mts_temporal_pending_{false};
  bool mts_temporal_require_reference_{false};
  std::uint64_t mts_temporal_pending_through_{0};
  DispatchDecision mts_temporal_reference_{};
  std::size_t optional_setup_failure_step_{0};
  bool acceleration_exception_latched_{false};
  bool mts_eq_recovery_blocked_{false};
  bool forecast_metadata_trustworthy_{true};
  bool forecast_timestamps_trusted_{false};
  std::uint64_t forecast_metadata_valid_from_{0};
  std::uint64_t forecast_metadata_valid_through_{0};
  std::vector<bool> forecast_actual_observed_;
  std::size_t forecast_overdue_cursor_{0};
  std::vector<QueuedRequest> queue_;
  std::vector<std::thread> workers_;
  std::set<std::tuple<std::string, std::string, std::uint64_t>> seen_job_ids_;
  std::size_t seen_job_capacity_{zonalsdv::common::max_generated_releases};
  std::vector<zonalsdv::common::TerminalOutcome> terminal_outcomes_;
  std::vector<FreshnessCheck> freshness_checks_;
  std::vector<TraceEvent> trace_;
  std::vector<DispatchTelemetryEvent> dispatch_telemetry_;
  RuntimeCounts counts_;
  std::uint64_t next_enqueue_order_{0};
  std::uint64_t next_trace_event_sequence_{0};
  std::uint64_t next_dispatch_event_sequence_{0};
  std::size_t active_workers_{0};
  std::size_t ready_worker_count_{0};
  bool workers_paused_{false};
  bool started_{false};
  bool stopping_{false};
};

[[nodiscard]] std::uint64_t deterministic_cpu_work(std::uint64_t iterations,
                                                   std::uint64_t seed) noexcept;

}
