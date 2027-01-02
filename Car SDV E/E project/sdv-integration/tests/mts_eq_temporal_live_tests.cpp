#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <limits>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

using namespace zonalsdv::sdv;

class FixtureRuntime : public VehicleServiceFramework {
  struct SetupClock { std::atomic<bool> enabled{true}; };
  static RuntimeOptions prepare(RuntimeOptions options, const std::shared_ptr<SetupClock>& setup) {
    auto clock = options.monotonic_clock;
    options.monotonic_clock = [setup, clock] { return setup->enabled ? std::uint64_t{1} : clock(); };
    options.release_forecasts.clear();
    options.periodic_forecast_descriptors.clear();
    return options;
  }
  FixtureRuntime(RuntimeOptions options, std::shared_ptr<SetupClock> setup, std::vector<std::uint64_t> ttls)
      : VehicleServiceFramework(prepare(options, setup)), setup_(std::move(setup)),
        forecasts_(std::move(options.release_forecasts)),
        descriptors_(std::move(options.periodic_forecast_descriptors)), ttls_(std::move(ttls)) {}
  bool configure(std::vector<ReleaseForecast> forecasts,
                 std::vector<PeriodicForecastDescriptor> descriptors) {
    setup_->enabled = true;
    const auto origin = issue_timestamp_origin();
    assert(origin);
    events_.clear();
    for (auto& forecast : forecasts) {
      assert(forecast.forecast_index < ttls_.size());
      const TimestampPlanOffsets offsets{static_cast<std::int64_t>(forecast.release_ns - 1),
          static_cast<std::int64_t>(forecast.deadline_ns - 1),
          ttls_[forecast.forecast_index] > forecast.release_ns
              ? std::optional<std::int64_t>{static_cast<std::int64_t>(ttls_[forecast.forecast_index] - 1)}
              : std::nullopt};
      const auto plan = issue_timestamp_plan(*origin, offsets, {forecast.id, forecast.forecast_index});
      assert(plan);
      forecast.timestamp_capability = std::make_shared<const TimestampCapability>(plan->forecast());
      if (forecast.release_ns == 1) {
        const auto event = issue_timestamp_event(*plan);
        assert(event);
        events_.emplace_back(forecast.forecast_index, std::make_shared<const TimestampCapability>(*event));
      }
    }
    setup_->enabled = false;
    forecasts_ = forecasts;
    return VehicleServiceFramework::configure_release_forecasts(std::move(forecasts), std::move(descriptors));
  }
  bool start_fixture(bool paused) {
    if (!VehicleServiceFramework::start_paused()) return false;
    if (!forecasts_.empty() && !configure(forecasts_, descriptors_)) return false;
    setup_->enabled = false;
    return paused || VehicleServiceFramework::release_workers();
  }
 public:
  explicit FixtureRuntime(RuntimeOptions options, std::vector<std::uint64_t> ttls = {90, 90, 90})
      : FixtureRuntime(std::move(options), std::make_shared<SetupClock>(), std::move(ttls)) {}
  bool start() { return start_fixture(false); }
  bool start_paused() { return start_fixture(true); }
  bool configure_release_forecasts(std::vector<ReleaseForecast> forecasts,
                                   std::vector<PeriodicForecastDescriptor> descriptors) {
    return configure(std::move(forecasts), std::move(descriptors));
  }
  RuntimeRequest tag(RuntimeRequest request) {
    for (const auto& forecast : forecasts_) {
      if (forecast.forecast_index == request.forecast_index &&
          forecast.id.task_id == request.release.id.task_id &&
          forecast.id.run_id == request.release.id.run_id &&
          forecast.id.sequence == request.release.id.sequence) {
        for (const auto& event : events_) {
          if (event.first == forecast.forecast_index) request.timestamp_capability = event.second;
        }
        break;
      }
    }
    return request;
  }
  DispatchResult dispatch(std::string_view service, RuntimeRequest request) {
    return VehicleServiceFramework::dispatch(service, tag(std::move(request)));
  }
  std::vector<DispatchResult> dispatch_same_release_batch(std::vector<BatchDispatchItem> items) {
    for (auto& item : items) item.request = tag(std::move(item.request));
    return VehicleServiceFramework::dispatch_same_release_batch(std::move(items));
  }
 private:
  std::shared_ptr<SetupClock> setup_;
  std::vector<ReleaseForecast> forecasts_;
  std::vector<PeriodicForecastDescriptor> descriptors_;
  std::vector<std::uint64_t> ttls_;
  std::vector<std::pair<std::uint64_t, std::shared_ptr<const TimestampCapability>>> events_;
};

struct WorkerObservation {
  RuntimeCounts counts;
  unsigned handled;
  bool region_cleared_before_handler;
  std::vector<zonalsdv::common::TerminalOutcome> terminals;
  bool idle;
  std::uint64_t clock_calls;
};

bool same_decision(const DispatchDecision& left, const DispatchDecision& right) {
  const auto& first = left.pcas_work;
  const auto& second = right.pcas_work;
  return left.selected_index == right.selected_index && left.wake_ns == right.wake_ns &&
      left.forecasts_examined == right.forecasts_examined && left.pcas_action == right.pcas_action &&
      left.pcas_fallback_reason == right.pcas_fallback_reason &&
      left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
      left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
      left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
      left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
      left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
      left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
      left.pcas_prediction_steps == right.pcas_prediction_steps &&
      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget &&
      first.recorded == second.recorded && first.forecast_visits == second.forecast_visits &&
      first.forecast_charged == second.forecast_charged &&
      first.alternative_attempts == second.alternative_attempts &&
      first.baseline_entries == second.baseline_entries && first.baseline_completions == second.baseline_completions &&
      first.alternative_entries == second.alternative_entries && first.alternative_completions == second.alternative_completions &&
      first.wait_entries == second.wait_entries && first.wait_completions == second.wait_completions;
}

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static void observe(VehicleServiceFramework& runtime, std::uint64_t index) {
    std::lock_guard lock(runtime.mutex_);
    runtime.observe_forecast_locked(index);
  }
  static DispatchResult enqueue(FixtureRuntime& runtime, RuntimeRequest request) {
    request = runtime.tag(std::move(request));
    std::lock_guard lock(runtime.mutex_);
    return runtime.dispatch_locked("svc", std::move(request), 10);
  }
  static DispatchDecision decide(VehicleServiceFramework& runtime, std::uint64_t now) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.next_dispatch(now);
  }
  static void expire(VehicleServiceFramework& runtime, std::uint64_t now) {
    std::lock_guard lock(runtime.mutex_);
    runtime.expire_queued_locked(now);
  }
  static void mismatch(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.invalidate_pcas_acceleration_locked(VehicleServiceFramework::AccelerationException::Mismatch);
  }
  static void overrun(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.invalidate_pcas_acceleration_locked(VehicleServiceFramework::AccelerationException::Overrun);
  }
  static bool has_region(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.mts_temporal_region_.has_value();
  }
  static std::uint64_t version(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.mts_temporal_version_;
  }
  static void set_max_version(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    runtime.mts_temporal_version_ = std::numeric_limits<std::uint64_t>::max();
  }
  static bool version_exhausted(VehicleServiceFramework& runtime) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.mts_temporal_version_exhausted_;
  }
};
}

RuntimeOptions options(MtsEqLevel level) {
  RuntimeOptions value;
  value.queue_capacity = 2;
  value.policy = SchedulingPolicy::Pcas;
  value.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
  value.release_forecasts = {{1, 100, 10, 0, {"a", 0, "run"}, 1, 1000},
                             {1, 100, 10, 1, {"a", 1, "run"}, 1, 1000}};
  value.periodic_forecast_descriptors = {{"a", "run", 1, 100, 99, 2, 2, 10}};
  value.mts_eq_level = level;
  value.monotonic_clock = [] { return std::uint64_t{10}; };
  return value;
}

RuntimeRequest request(std::uint64_t sequence, std::uint64_t ttl) {
  return RuntimeRequest{{{"a", sequence, "run"}, 1, 100, ttl}, 1, 0, 10, sequence};
}

int main() {
  FixtureRuntime runtime(options(MtsEqLevel::CertifiedBoundary), {30, 30});
  assert(runtime.register_service("svc", [](const RuntimeRequest&) {}));
  const auto before_start = ForecastIndexTestAccess::version(runtime);
  assert(runtime.start_paused());
  assert(ForecastIndexTestAccess::version(runtime) > before_start);
  ForecastIndexTestAccess::observe(runtime, 0);
  ForecastIndexTestAccess::observe(runtime, 1);
  assert(ForecastIndexTestAccess::enqueue(runtime, request(0, 30)) == DispatchResult::Accepted);
  const auto initial = ForecastIndexTestAccess::decide(runtime, 10);
  assert(initial.pcas_action == PcasAction::EdfFastPath);
  const std::vector<DispatchCandidate> candidates{{1, 100, 10, 0, 1, 0}};
  assert(same_decision(initial, select_pcas(10, candidates, {}, *options(MtsEqLevel::Reference).pcas)));
  assert(ForecastIndexTestAccess::has_region(runtime));
  const auto reused = ForecastIndexTestAccess::decide(runtime, 11);
  assert(same_decision(reused, select_pcas(11, candidates, {}, *options(MtsEqLevel::Reference).pcas)));
  assert(runtime.counts().mts_eq_temporal_reuse_hits == 1);
  const auto before_observation = ForecastIndexTestAccess::version(runtime);
  ForecastIndexTestAccess::observe(runtime, 0);
  assert(ForecastIndexTestAccess::version(runtime) > before_observation);
  assert(!ForecastIndexTestAccess::has_region(runtime));
  static_cast<void>(ForecastIndexTestAccess::decide(runtime, 11));
  assert(ForecastIndexTestAccess::has_region(runtime));
  const auto before_enqueue = ForecastIndexTestAccess::version(runtime);
  assert(ForecastIndexTestAccess::enqueue(runtime, request(1, 30)) == DispatchResult::Accepted);
  assert(ForecastIndexTestAccess::version(runtime) > before_enqueue);
  assert(!ForecastIndexTestAccess::has_region(runtime));
  assert(runtime.counts().mts_eq_temporal_invalidations > 0);
  const auto two_candidates = ForecastIndexTestAccess::decide(runtime, 12);
  const std::vector<DispatchCandidate> pair{{1, 100, 10, 0, 1, 0}, {1, 100, 10, 1, 1, 1}};
  assert(same_decision(two_candidates, select_pcas(12, pair, {}, *options(MtsEqLevel::Reference).pcas)));
  assert(ForecastIndexTestAccess::has_region(runtime));
  const auto before_ttl = ForecastIndexTestAccess::version(runtime);
  const auto ttl_decision = ForecastIndexTestAccess::decide(runtime, 30);
  assert(ForecastIndexTestAccess::version(runtime) > before_ttl);
  assert(ttl_decision.pcas_action == PcasAction::NotApplicable);
  assert(!ForecastIndexTestAccess::has_region(runtime));
  ForecastIndexTestAccess::expire(runtime, 30);
  assert(!ForecastIndexTestAccess::has_region(runtime));
  assert(runtime.counts().expired_before_work == 2);
  runtime.stop();

  auto configurable_options = options(MtsEqLevel::CertifiedBoundary);
  const auto configured_forecasts = configurable_options.release_forecasts;
  const auto configured_descriptors = configurable_options.periodic_forecast_descriptors;
  configurable_options.release_forecasts.clear();
  configurable_options.periodic_forecast_descriptors.clear();
  FixtureRuntime configurable(configurable_options);
  assert(configurable.register_service("svc", [](const RuntimeRequest&) {}));
  assert(configurable.start_paused());
  const auto before_paused_arrival = ForecastIndexTestAccess::version(configurable);
  assert(configurable.dispatch("svc", request(0, 90)) == DispatchResult::InvalidRequest);
  assert(ForecastIndexTestAccess::version(configurable) > before_paused_arrival &&
         configurable.counts().acceleration_exception_mismatch == 0);
  const auto before_configuration = ForecastIndexTestAccess::version(configurable);
  assert(configurable.configure_release_forecasts(configured_forecasts, configured_descriptors));
  assert(ForecastIndexTestAccess::version(configurable) > before_configuration);
  const auto before_stop = ForecastIndexTestAccess::version(configurable);
  configurable.stop();
  assert(ForecastIndexTestAccess::version(configurable) > before_stop);

  FixtureRuntime mismatch(options(MtsEqLevel::CertifiedBoundary));
  assert(mismatch.register_service("svc", [](const RuntimeRequest&) {}));
  assert(mismatch.start_paused());
  ForecastIndexTestAccess::observe(mismatch, 0);
  ForecastIndexTestAccess::observe(mismatch, 1);
  assert(ForecastIndexTestAccess::enqueue(mismatch, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(mismatch, 10));
  assert(ForecastIndexTestAccess::has_region(mismatch));
  ForecastIndexTestAccess::mismatch(mismatch);
  assert(!ForecastIndexTestAccess::has_region(mismatch));
  const auto hits = mismatch.counts().mts_eq_temporal_uses;
  static_cast<void>(ForecastIndexTestAccess::decide(mismatch, 11));
  assert(mismatch.counts().mts_eq_temporal_uses == hits);
  mismatch.stop();

  auto recovery_options = options(MtsEqLevel::CertifiedBoundary);
  recovery_options.mts_eq_auto_recovery = true;
  FixtureRuntime recovery(recovery_options);
  assert(recovery.register_service("svc", [](const RuntimeRequest&) {}));
  assert(recovery.start_paused());
  ForecastIndexTestAccess::observe(recovery, 0);
  ForecastIndexTestAccess::observe(recovery, 1);
  assert(ForecastIndexTestAccess::enqueue(recovery, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(recovery, 10));
  const auto before_overrun = ForecastIndexTestAccess::version(recovery);
  assert(ForecastIndexTestAccess::has_region(recovery));
  ForecastIndexTestAccess::overrun(recovery);
  assert(!ForecastIndexTestAccess::has_region(recovery));
  assert(ForecastIndexTestAccess::version(recovery) > before_overrun);
  const auto recovered = ForecastIndexTestAccess::decide(recovery, 11);
  assert(same_decision(recovered, select_pcas(11, candidates, {}, *options(MtsEqLevel::Reference).pcas)));
  assert(recovery.counts().mts_eq_recoveries == 1 && recovery.counts().mts_eq_temporal_uses == 2);
  assert(ForecastIndexTestAccess::has_region(recovery));
  recovery.stop();

  FixtureRuntime horizon(options(MtsEqLevel::CertifiedBoundary));
  assert(horizon.register_service("svc", [](const RuntimeRequest&) {}));
  assert(horizon.start_paused());
  ForecastIndexTestAccess::observe(horizon, 0);
  ForecastIndexTestAccess::observe(horizon, 1);
  assert(ForecastIndexTestAccess::enqueue(horizon, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(horizon, 10));
  assert(ForecastIndexTestAccess::has_region(horizon));
  const auto horizon_equal = ForecastIndexTestAccess::decide(horizon, 50);
  assert(same_decision(horizon_equal, select_pcas(50, candidates, {}, *options(MtsEqLevel::Reference).pcas)));
  assert(horizon.counts().mts_eq_temporal_reuse_hits == 1);
  const auto boundary_hits_before_expiry = horizon.counts().mts_eq_boundary_hits;
  const auto horizon_decision = ForecastIndexTestAccess::decide(horizon, 51);
  assert(horizon_decision.pcas_action == PcasAction::EdfFastPath);
  assert(!ForecastIndexTestAccess::has_region(horizon));
  assert(horizon.counts().mts_eq_temporal_uses == 2);
  assert(horizon.counts().mts_eq_boundary_hits == boundary_hits_before_expiry);
  horizon.stop();

  FixtureRuntime regression(options(MtsEqLevel::CertifiedBoundary));
  assert(regression.register_service("svc", [](const RuntimeRequest&) {}));
  assert(regression.start_paused());
  ForecastIndexTestAccess::observe(regression, 0);
  ForecastIndexTestAccess::observe(regression, 1);
  assert(ForecastIndexTestAccess::enqueue(regression, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(regression, 10));
  static_cast<void>(ForecastIndexTestAccess::decide(regression, 11));
  assert(regression.counts().mts_eq_temporal_reuse_hits == 1);
  static_cast<void>(ForecastIndexTestAccess::decide(regression, 9));
  assert(!ForecastIndexTestAccess::has_region(regression));
  assert(regression.counts().mts_eq_temporal_reuse_hits == 1);
  regression.stop();

  FixtureRuntime exhausted(options(MtsEqLevel::CertifiedBoundary));
  assert(exhausted.register_service("svc", [](const RuntimeRequest&) {}));
  assert(exhausted.start_paused());
  ForecastIndexTestAccess::observe(exhausted, 0);
  ForecastIndexTestAccess::observe(exhausted, 1);
  assert(ForecastIndexTestAccess::enqueue(exhausted, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(exhausted, 10));
  assert(ForecastIndexTestAccess::has_region(exhausted));
  ForecastIndexTestAccess::set_max_version(exhausted);
  ForecastIndexTestAccess::observe(exhausted, 0);
  assert(ForecastIndexTestAccess::version_exhausted(exhausted));
  static_cast<void>(ForecastIndexTestAccess::decide(exhausted, 11));
  assert(!ForecastIndexTestAccess::has_region(exhausted));
  exhausted.stop();

  auto future_options = options(MtsEqLevel::CertifiedBoundary);
  future_options.release_forecasts[1] = {200, 300, 10, 1, {"b", 0, "run"}, 1, 1000};
  future_options.periodic_forecast_descriptors = {{"a", "run", 1, 100, 99, 1, 1, 10},
                                                  {"b", "run", 200, 100, 100, 1, 1, 10}};
  FixtureRuntime future(future_options);
  assert(future.register_service("svc", [](const RuntimeRequest&) {}));
  assert(future.start_paused());
  ForecastIndexTestAccess::observe(future, 0);
  assert(ForecastIndexTestAccess::enqueue(future, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(future, 10));
  assert(!ForecastIndexTestAccess::has_region(future));
  assert(future.counts().mts_eq_temporal_uses == 0);
  future.stop();

  FixtureRuntime admission_ttl(options(MtsEqLevel::CertifiedBoundary), {90, 10});
  assert(admission_ttl.register_service("svc", [](const RuntimeRequest&) {}));
  assert(admission_ttl.start_paused());
  ForecastIndexTestAccess::observe(admission_ttl, 0);
  ForecastIndexTestAccess::observe(admission_ttl, 1);
  assert(ForecastIndexTestAccess::enqueue(admission_ttl, request(0, 90)) == DispatchResult::Accepted);
  static_cast<void>(ForecastIndexTestAccess::decide(admission_ttl, 10));
  assert(ForecastIndexTestAccess::has_region(admission_ttl));
  assert(ForecastIndexTestAccess::enqueue(admission_ttl, request(1, 10)) == DispatchResult::Expired);
  assert(!ForecastIndexTestAccess::has_region(admission_ttl));
  assert(admission_ttl.counts().expired_before_work == 1 && admission_ttl.queue_depth() == 1 &&
         admission_ttl.terminal_outcomes().size() == 1);
  admission_ttl.stop();

  FixtureRuntime admission_before_ttl(options(MtsEqLevel::CertifiedBoundary), {11, 90});
  assert(admission_before_ttl.register_service("svc", [](const RuntimeRequest&) {}));
  assert(admission_before_ttl.start_paused());
  assert(ForecastIndexTestAccess::enqueue(admission_before_ttl, request(0, 11)) == DispatchResult::Accepted);
  assert(admission_before_ttl.counts().expired_before_work == 0);
  admission_before_ttl.stop();

  const auto run_worker = [](MtsEqLevel level, unsigned clock_mode) {
    auto config = options(level);
    config.release_forecasts.resize(1);
    config.periodic_forecast_descriptors[0].burst_size = 1;
    config.periodic_forecast_descriptors[0].count = 1;
    std::atomic<std::uint64_t> calls{0};
    config.monotonic_clock = [&calls, clock_mode] {
      const auto call = calls.fetch_add(1);
      if ((clock_mode == 1 && call >= 3) || (clock_mode == 2 && call >= 4)) return std::uint64_t{31};
      if (clock_mode == 3 && call == 3) return std::uint64_t{0};
      if (clock_mode == 7 && call == 3) return std::uint64_t{9};
      if (clock_mode == 8 && call == 3) return std::uint64_t{11};
      if (clock_mode == 9 && call == 3) return std::uint64_t{31};
      if (clock_mode == 4 && call >= 3) return std::uint64_t{11};
      if (clock_mode == 5 && call >= 3) return std::uint64_t{29};
      if (clock_mode == 6 && call >= 3) return std::uint64_t{30};
      return std::uint64_t{10};
    };
    FixtureRuntime worker(config, {30});
    std::atomic<unsigned> handled{0};
    std::atomic<bool> cleared{false};
    assert(worker.register_service("svc", [&](const RuntimeRequest&) {
      cleared = !ForecastIndexTestAccess::has_region(worker) &&
                worker.counts().mts_eq_temporal_invalidations > 0;
      ++handled;
    }));
    assert(worker.start());
    assert(worker.dispatch_same_release_batch({{"svc", request(0, 30)}})[0] == DispatchResult::Accepted);
    const bool idle = worker.wait_idle(std::chrono::milliseconds{500});
    worker.stop();
    return WorkerObservation{worker.counts(), handled.load(), cleared.load(), worker.terminal_outcomes(), idle, calls.load()};
  };
  const auto live = run_worker(MtsEqLevel::CertifiedBoundary, 0);
  assert(live.counts.mts_eq_temporal_uses == 1 && live.counts.mts_eq_temporal_commit_checks == 1 &&
         live.counts.mts_eq_temporal_commit_reuses == 1);
  assert(live.counts.mts_eq_temporal_invalidations > 0);
  assert(live.handled == 1 && live.region_cleared_before_handler);
  const auto progressed = run_worker(MtsEqLevel::CertifiedBoundary, 4);
  assert(progressed.counts.mts_eq_temporal_commit_reuses == 1 &&
         progressed.counts.mts_eq_temporal_commit_fallbacks == 0 && progressed.handled == 1);
  const auto boundary = run_worker(MtsEqLevel::CertifiedBoundary, 5);
  assert(boundary.counts.mts_eq_temporal_commit_reuses == 1 &&
         boundary.counts.mts_eq_temporal_commit_fallbacks == 0 && boundary.handled == 1);
  const auto ttl_boundary = run_worker(MtsEqLevel::CertifiedBoundary, 6);
  assert(ttl_boundary.counts.mts_eq_temporal_commit_reuses == 1 &&
         ttl_boundary.counts.mts_eq_temporal_commit_fallbacks == 1 &&
         ttl_boundary.counts.expired_before_work == 1 && ttl_boundary.handled == 0);
  const auto reference = run_worker(MtsEqLevel::Reference, 1);
  const auto expired = run_worker(MtsEqLevel::CertifiedBoundary, 1);
  assert(expired.counts.mts_eq_temporal_commit_fallbacks == 1);
  assert(expired.counts.expired_before_work == reference.counts.expired_before_work &&
         expired.counts.released == reference.counts.released &&
         expired.counts.deadline_miss_count == reference.counts.deadline_miss_count &&
         expired.counts.completed_on_time == reference.counts.completed_on_time &&
         expired.counts.dropped == reference.counts.dropped && expired.handled == reference.handled);
  assert(expired.terminals.size() == 1 && reference.terminals.size() == 1);
  assert(expired.terminals[0].id.task_id == reference.terminals[0].id.task_id &&
         expired.terminals[0].id.sequence == reference.terminals[0].id.sequence &&
         expired.terminals[0].id.run_id == reference.terminals[0].id.run_id &&
         expired.terminals[0].status == reference.terminals[0].status &&
         expired.terminals[0].reason == reference.terminals[0].reason &&
         expired.terminals[0].terminal_ns == reference.terminals[0].terminal_ns &&
         expired.terminals[0].work_completion_ns == reference.terminals[0].work_completion_ns &&
         expired.terminals[0].result_delivery_ns == reference.terminals[0].result_delivery_ns);
  const auto expired_after_sample = run_worker(MtsEqLevel::CertifiedBoundary, 2);
  assert(expired_after_sample.counts.mts_eq_temporal_commit_fallbacks == 0 &&
          expired_after_sample.counts.mts_eq_temporal_commit_reuses == 1 &&
          expired_after_sample.counts.expired_after_work == 1 && expired_after_sample.handled == 1);
  const auto later_reference = run_worker(MtsEqLevel::Reference, 2);
  const auto later_temporal = run_worker(MtsEqLevel::CertifiedBoundary, 2);
  assert(later_reference.idle && later_temporal.idle && later_reference.handled == 1 &&
         later_temporal.handled == later_reference.handled);
  assert(later_reference.clock_calls == later_temporal.clock_calls);
  assert(later_reference.counts.expired_after_work == 1 && later_temporal.counts.expired_after_work == 1);
  assert(later_reference.terminals.size() == 1 && later_temporal.terminals.size() == 1 &&
         later_reference.terminals[0].reason == zonalsdv::common::TerminalReason::TtlExpiredAfterWork &&
          later_temporal.terminals[0].reason == later_reference.terminals[0].reason);
  const auto clock_failed_safely = [](const WorkerObservation& observation) {
    return !observation.idle && observation.counts.clock_failed && observation.handled == 0 &&
           observation.counts.released == 1 && observation.counts.unfinished_after_drain == 1 &&
           observation.counts.deadline_miss_count == 1 && observation.counts.dispatch_clock_unavailable == 1 &&
           observation.terminals.empty();
  };
  for (const unsigned mode : {3U, 7U}) {
    const auto reference_failure = run_worker(MtsEqLevel::Reference, mode);
    const auto temporal_failure = run_worker(MtsEqLevel::CertifiedBoundary, mode);
    assert(clock_failed_safely(reference_failure) && "reference clock failure");
    assert(clock_failed_safely(temporal_failure) && "temporal commit clock failure");
  }
  const auto reference_dequeue_regression = run_worker(MtsEqLevel::Reference, 8);
  const auto temporal_dequeue_regression = run_worker(MtsEqLevel::CertifiedBoundary, 8);
  assert(clock_failed_safely(reference_dequeue_regression) && "reference dequeue regression");
  assert(clock_failed_safely(temporal_dequeue_regression) && "temporal dequeue regression");
  const auto regressed_after_expiry = run_worker(MtsEqLevel::CertifiedBoundary, 9);
  const auto reference_after_expiry = run_worker(MtsEqLevel::Reference, 9);
  assert(regressed_after_expiry.idle && reference_after_expiry.idle &&
          regressed_after_expiry.handled == reference_after_expiry.handled &&
          regressed_after_expiry.clock_calls == reference_after_expiry.clock_calls &&
          regressed_after_expiry.terminals.size() == 1 && reference_after_expiry.terminals.size() == 1 &&
          regressed_after_expiry.terminals[0].reason == reference_after_expiry.terminals[0].reason);

  for (const unsigned mode : {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U}) {
    const auto baseline = run_worker(MtsEqLevel::Reference, mode);
    const auto temporal = run_worker(MtsEqLevel::CertifiedBoundary, mode);
    assert(baseline.handled == temporal.handled && baseline.idle == temporal.idle &&
           baseline.clock_calls == temporal.clock_calls &&
           baseline.terminals.size() == temporal.terminals.size());
    for (std::size_t index = 0; index < baseline.terminals.size(); ++index) {
      assert(baseline.terminals[index].status == temporal.terminals[index].status &&
             baseline.terminals[index].reason == temporal.terminals[index].reason);
    }
  }

  const auto run_trace = [](MtsEqLevel level) {
    auto config = options(level);
    config.release_forecasts.resize(1);
    config.periodic_forecast_descriptors[0].burst_size = 1;
    config.periodic_forecast_descriptors[0].count = 1;
    config.tracing_enabled = true;
    config.thread_cpu_clock = [] { return std::optional<std::uint64_t>{1}; };
    FixtureRuntime worker(config);
    assert(worker.register_service("svc", [](const RuntimeRequest&) {}));
    assert(worker.start());
    assert(worker.dispatch_same_release_batch({{"svc", request(0, 90)}})[0] == DispatchResult::Accepted);
    assert(worker.wait_idle(std::chrono::milliseconds{500}));
    worker.stop();
    return worker.trace_snapshot();
  };
  const auto reference_trace = run_trace(MtsEqLevel::Reference);
  const auto temporal_trace = run_trace(MtsEqLevel::CertifiedBoundary);
  assert(reference_trace.size() == temporal_trace.size());
  for (std::size_t index = 0; index < reference_trace.size(); ++index) {
    const auto& first = reference_trace[index];
    const auto& second = temporal_trace[index];
    assert(first.id.task_id == second.id.task_id && first.id.sequence == second.id.sequence &&
           first.id.run_id == second.id.run_id && first.stage == second.stage &&
           first.timestamp_ns == second.timestamp_ns && first.thread_cpu_timestamp_ns == second.thread_cpu_timestamp_ns &&
           first.event_sequence == second.event_sequence && first.enqueue_order == second.enqueue_order &&
           first.worker_index == second.worker_index && first.queue_depth == second.queue_depth &&
           first.active_workers == second.active_workers && first.decision_started_ns == second.decision_started_ns &&
           first.decision_completed_ns == second.decision_completed_ns);
  }

  std::mutex handler_mutex;
  std::condition_variable handler_changed;
  bool handler_entered = false;
  bool handler_release = false;
  auto concurrent_options = options(MtsEqLevel::CertifiedBoundary);
  concurrent_options.tracing_enabled = true;
  FixtureRuntime concurrent(concurrent_options);
  assert(concurrent.register_service("svc", [&](const RuntimeRequest& current) {
    if (current.release.id.sequence != 0) return;
    std::unique_lock lock(handler_mutex);
    handler_entered = true;
    handler_changed.notify_all();
    handler_changed.wait(lock, [&] { return handler_release; });
  }));
  assert(concurrent.start());
  const auto initial_batch = concurrent.dispatch_same_release_batch({{"svc", request(0, 90)}, {"svc", request(1, 90)}});
  assert(initial_batch.size() == 2 && initial_batch[0] == DispatchResult::Accepted &&
         initial_batch[1] == DispatchResult::Accepted);
  {
    std::unique_lock lock(handler_mutex);
    assert(handler_changed.wait_for(lock, std::chrono::milliseconds{500}, [&] { return handler_entered; }));
  }
  static_cast<void>(ForecastIndexTestAccess::decide(concurrent, 10));
  assert(ForecastIndexTestAccess::has_region(concurrent));
  const auto before_rejection = concurrent.counts();
  const auto version_before_rejection = ForecastIndexTestAccess::version(concurrent);
  const auto depth_before_rejection = concurrent.queue_depth();
  const auto terminals_before_rejection = concurrent.terminal_outcomes().size();
  const auto traces_before_rejection = concurrent.trace_snapshot().size();
  RuntimeRequest unexpected{{{"unexpected", 0, "run"}, 1, 100, std::nullopt}, 1, 0, 10, 99};
  const auto rejection = concurrent.dispatch_same_release_batch({{"svc", unexpected}});
  assert(rejection.size() == 1 && rejection[0] == DispatchResult::InvalidRequest);
  assert(ForecastIndexTestAccess::version(concurrent) > version_before_rejection);
  assert(!ForecastIndexTestAccess::has_region(concurrent));
  assert(concurrent.counts().released == before_rejection.released &&
         concurrent.queue_depth() == depth_before_rejection &&
         concurrent.terminal_outcomes().size() == terminals_before_rejection &&
         concurrent.trace_snapshot().size() == traces_before_rejection);
  {
    std::lock_guard lock(handler_mutex);
    handler_release = true;
  }
  handler_changed.notify_all();
  assert(concurrent.wait_idle(std::chrono::milliseconds{500}));
  concurrent.stop();
  assert(concurrent.counts().released == 2 && concurrent.counts().acceleration_exception_mismatch == 1);
  assert(concurrent.terminal_outcomes().size() == 2);

  auto enqueue_options = options(MtsEqLevel::CertifiedBoundary);
  enqueue_options.queue_capacity = 3;
  enqueue_options.release_forecasts.push_back({1, 9, 1, 2, {"c", 0, "run"}, 1, 1000});
  enqueue_options.periodic_forecast_descriptors.push_back({"c", "run", 1, 100, 8, 1, 1, 1});
  handler_entered = false;
  handler_release = false;
  FixtureRuntime concurrent_enqueue(enqueue_options);
  assert(concurrent_enqueue.register_service("svc", [&](const RuntimeRequest& current) {
    if (current.release.id.task_id != "a" || current.release.id.sequence != 0) return;
    std::unique_lock lock(handler_mutex);
    handler_entered = true;
    handler_changed.notify_all();
    handler_changed.wait(lock, [&] { return handler_release; });
  }));
  assert(concurrent_enqueue.start());
  RuntimeRequest third{{{"c", 0, "run"}, 1, 9, 90}, 1, 0, 1, 2};
  assert(concurrent_enqueue.dispatch_same_release_batch({{"missing", third}})[0] == DispatchResult::UnknownService);
  const auto queued_batch = concurrent_enqueue.dispatch_same_release_batch({{"svc", request(0, 90)}, {"svc", request(1, 90)}});
  assert(queued_batch.size() == 2 && queued_batch[0] == DispatchResult::Accepted &&
         queued_batch[1] == DispatchResult::Accepted);
  {
    std::unique_lock lock(handler_mutex);
    assert(handler_changed.wait_for(lock, std::chrono::milliseconds{500}, [&] { return handler_entered; }));
  }
  static_cast<void>(ForecastIndexTestAccess::decide(concurrent_enqueue, 10));
  assert(ForecastIndexTestAccess::has_region(concurrent_enqueue));
  assert(concurrent_enqueue.dispatch_same_release_batch({{"svc", third}})[0] == DispatchResult::Accepted);
  assert(!ForecastIndexTestAccess::has_region(concurrent_enqueue));
  {
    std::lock_guard lock(handler_mutex);
    handler_release = true;
  }
  handler_changed.notify_all();
  assert(concurrent_enqueue.wait_idle(std::chrono::milliseconds{500}));
  concurrent_enqueue.stop();
  assert(concurrent_enqueue.counts().released == 3 && concurrent_enqueue.terminal_outcomes().size() == 3 &&
         concurrent_enqueue.counts().late == 1 && concurrent_enqueue.counts().deadline_miss_count == 1);
}
