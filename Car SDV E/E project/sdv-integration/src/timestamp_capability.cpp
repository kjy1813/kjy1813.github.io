#include "sdv/timestamp_capability.hpp"
#include "sdv/runtime.hpp"

#include <limits>
#include <utility>

namespace zonalsdv::sdv {
namespace {
std::optional<std::uint64_t> add_offset(std::uint64_t sample, std::int64_t offset) {
  if (offset >= 0) {
    const auto amount = static_cast<std::uint64_t>(offset);
    if (amount > std::numeric_limits<std::uint64_t>::max() - sample) return std::nullopt;
    return sample + amount;
  }
  const auto amount = static_cast<std::uint64_t>(-(offset + 1)) + 1;
  if (amount > sample) return std::nullopt;
  return sample - amount;
}
}

TimestampIssuer::TimestampIssuer(std::function<std::uint64_t()> clock)
    : clock_(std::move(clock)), identity_(std::make_shared<const int>(0)) {}

void TimestampIssuer::advance_epoch() noexcept {
  if (generation_ == std::numeric_limits<std::uint64_t>::max()) {
    exhausted_ = true;
  } else {
    ++generation_;
  }
  last_sample_.reset();
  planned_jobs_.clear();
  planned_indexes_.clear();
}

std::optional<TimestampCapability> TimestampIssuer::issue(const TimestampOffsets& offsets) {
  return issue_with_status(offsets).capability;
}

TimestampIssueResult TimestampIssuer::issue_with_status(const TimestampOffsets& offsets) {
  if (exhausted_) return {TimestampIssueStatus::Exhausted, std::nullopt};
  std::uint64_t sample = 0;
  try {
    sample = clock_();
  } catch (...) {
    advance_epoch();
    return {TimestampIssueStatus::ClockFailure, std::nullopt};
  }
  if (sample == 0 || (last_sample_ && sample < *last_sample_)) {
    advance_epoch();
    return {TimestampIssueStatus::ClockFailure, std::nullopt};
  }
  last_sample_ = sample;
  const auto release = add_offset(sample, offsets.release_ns);
  const auto actual = add_offset(sample, offsets.actual_release_ns);
  const auto deadline = add_offset(sample, offsets.deadline_ns);
  const auto ttl = offsets.ttl_expiry_ns ? add_offset(sample, *offsets.ttl_expiry_ns) : std::nullopt;
  const auto forecast_release = add_offset(sample, offsets.forecast_release_ns);
  const auto forecast_deadline = add_offset(sample, offsets.forecast_deadline_ns);
  const auto observed = offsets.forecast_observed_at_ns ? add_offset(sample, *offsets.forecast_observed_at_ns) : std::nullopt;
  if (!release || !actual || !deadline || !forecast_release || !forecast_deadline ||
      (offsets.ttl_expiry_ns && !ttl) || (offsets.forecast_observed_at_ns && !observed)) {
    return {TimestampIssueStatus::InvalidOffsets, std::nullopt};
  }
  return {TimestampIssueStatus::Issued,
          TimestampCapability({*release, *actual, *deadline, ttl, *forecast_release,
                               *forecast_deadline, observed}, identity_, generation_)};
}

std::optional<TimestampPlan> TimestampIssuer::plan(const TimestampOrigin& origin,
    const TimestampPlanOffsets& offsets, const TimestampJobIdentity& job) {
  const auto& base = origin.capability_.values();
  if (!verify(origin.capability_, base)) return std::nullopt;
  if (job.id.task_id.empty() || !zonalsdv::common::is_valid_run_id(job.id.run_id)) return std::nullopt;
  if (offsets.release_ns < 0 || offsets.deadline_ns <= offsets.release_ns ||
      (offsets.ttl_expiry_ns && *offsets.ttl_expiry_ns <= offsets.release_ns)) return std::nullopt;
  const auto release = add_offset(base.release_ns, offsets.release_ns);
  const auto deadline = add_offset(base.release_ns, offsets.deadline_ns);
  const auto ttl = offsets.ttl_expiry_ns ? add_offset(base.release_ns, *offsets.ttl_expiry_ns) : std::nullopt;
  if (!release || !deadline || (offsets.ttl_expiry_ns && !ttl)) return std::nullopt;
  const auto key = std::make_tuple(job.id.run_id, job.id.task_id, job.id.sequence);
  if (planned_jobs_.size() >= 100'000 || planned_jobs_.count(key) ||
      planned_indexes_.count(job.forecast_index)) return std::nullopt;
  const auto binding = std::make_shared<const TimestampJobIdentity>(job);
  TimestampPlan result(TimestampCapability({*release, base.release_ns, *deadline, ttl,
      *release, *deadline, base.release_ns}, identity_, generation_,
      TimestampCapability::Kind::Forecast, binding));
  const auto inserted = planned_jobs_.insert(key);
  try {
    planned_indexes_.insert(job.forecast_index);
  } catch (...) {
    planned_jobs_.erase(inserted.first);
    throw;
  }
  return result;
}

TimestampIssueResult TimestampIssuer::event(const TimestampPlan& plan) {
  auto values = plan.forecast_.values();
  if (!verify(plan.forecast_, values) || *plan.consumed_) {
    return {TimestampIssueStatus::InvalidOffsets, std::nullopt};
  }
  const TimestampOffsets zero{0, 0, 0, std::nullopt, 0, 0, std::nullopt};
  const auto sample = issue_with_status(zero);
  if (!sample.capability) return sample;
  if (sample.capability->values().actual_release_ns < values.release_ns) {
    return {TimestampIssueStatus::InvalidOffsets, std::nullopt};
  }
  *plan.consumed_ = true;
  values.actual_release_ns = sample.capability->values().actual_release_ns;
  return {TimestampIssueStatus::Issued, TimestampCapability(values, identity_, generation_,
      TimestampCapability::Kind::Event, plan.forecast_.plan_binding_)};
}

bool TimestampIssuer::verify(const std::optional<TimestampCapability>& capability,
                             const TimestampValues& values) const noexcept {
  if (exhausted_ || !capability || capability->identity_ != identity_ ||
      capability->generation_ != generation_) return false;
  const auto& bound = capability->values_;
  return bound.release_ns == values.release_ns &&
      bound.actual_release_ns == values.actual_release_ns &&
      bound.deadline_ns == values.deadline_ns && bound.ttl_expiry_ns == values.ttl_expiry_ns &&
      bound.forecast_release_ns == values.forecast_release_ns &&
      bound.forecast_deadline_ns == values.forecast_deadline_ns &&
      bound.forecast_observed_at_ns == values.forecast_observed_at_ns;
}

std::optional<TimestampCapability> VehicleServiceFramework::issue_timestamp_capability(
    const TimestampOffsets& offsets) {
  std::lock_guard lock(mutex_);
  if (counts_.clock_failed || counts_.worker_allocation_failed) return std::nullopt;
  const auto result = timestamp_issuer_.issue_with_status(offsets);
  if (result.status == TimestampIssueStatus::ClockFailure) {
    invalidate_clock_locked();
  }
  return result.capability;
}

std::optional<TimestampOrigin> VehicleServiceFramework::issue_timestamp_origin() {
  const TimestampOffsets zero{0, 0, 0, std::nullopt, 0, 0, std::nullopt};
  const auto issued = issue_timestamp_capability(zero);
  if (!issued) return std::nullopt;
  return TimestampOrigin(*issued);
}

std::optional<TimestampPlan> VehicleServiceFramework::issue_timestamp_plan(
    const TimestampOrigin& origin, const TimestampPlanOffsets& offsets,
    const TimestampJobIdentity& job) {
  std::lock_guard lock(mutex_);
  if (counts_.clock_failed || counts_.worker_allocation_failed) return std::nullopt;
  std::lock_guard clock_lock(clock_mutex_);
  if (clock_sample_failed_) {
    invalidate_clock_locked();
    return std::nullopt;
  }
  return timestamp_issuer_.plan(origin, offsets, job);
}

std::optional<TimestampCapability> VehicleServiceFramework::issue_timestamp_event(const TimestampPlan& plan) {
  std::lock_guard lock(mutex_);
  if (counts_.clock_failed || counts_.worker_allocation_failed) return std::nullopt;
  const auto result = timestamp_issuer_.event(plan);
  if (result.status == TimestampIssueStatus::ClockFailure) invalidate_clock_locked();
  return result.capability;
}

bool VehicleServiceFramework::forecast_timestamp_trusted_locked(
    const ReleaseForecast& forecast) const {
  if (!forecast.timestamp_capability) return false;
  if (forecast.timestamp_capability->kind_ == TimestampCapability::Kind::Event) return false;
  const auto& binding = forecast.timestamp_capability->plan_binding_;
  if (binding && (binding->forecast_index != forecast.forecast_index ||
      binding->id.task_id != forecast.id.task_id || binding->id.run_id != forecast.id.run_id ||
      binding->id.sequence != forecast.id.sequence)) return false;
  auto values = forecast.timestamp_capability->values();
  values.forecast_release_ns = forecast.release_ns;
  values.forecast_deadline_ns = forecast.deadline_ns;
  values.forecast_observed_at_ns = forecast.observed_at_ns;
  return timestamp_issuer_.verify(*forecast.timestamp_capability, values);
}

bool VehicleServiceFramework::request_timestamp_trusted_locked(
    const RuntimeRequest& request, const ReleaseForecast& forecast) const {
  if (!request.timestamp_capability || !forecast_timestamp_trusted_locked(forecast) ||
      request.forecast_index != forecast.forecast_index ||
      request.release.id.task_id != forecast.id.task_id ||
      request.release.id.run_id != forecast.id.run_id ||
      request.release.id.sequence != forecast.id.sequence) return false;
  const auto& request_capability = *request.timestamp_capability;
  const auto& forecast_capability = *forecast.timestamp_capability;
  if (request_capability.kind_ == TimestampCapability::Kind::Forecast ||
      (forecast_capability.kind_ == TimestampCapability::Kind::Forecast &&
       (request_capability.kind_ != TimestampCapability::Kind::Event ||
        request_capability.plan_binding_ != forecast_capability.plan_binding_)) ||
      (forecast_capability.kind_ == TimestampCapability::Kind::Legacy &&
       request_capability.kind_ != TimestampCapability::Kind::Legacy)) return false;
  auto values = request.timestamp_capability->values();
  values.release_ns = request.release.release_ns;
  values.actual_release_ns = request.actual_release_ns;
  values.deadline_ns = request.release.deadline_ns;
  values.ttl_expiry_ns = request.release.ttl_expiry_ns;
  values.forecast_release_ns = forecast.release_ns;
  values.forecast_deadline_ns = forecast.deadline_ns;
  values.forecast_observed_at_ns = forecast.observed_at_ns;
  return timestamp_issuer_.verify(*request.timestamp_capability, values);
}
}
