#pragma once

#include "cp02/workload.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

namespace zonalsdv::sdv {

struct TimestampOffsets {
  std::int64_t release_ns;
  std::int64_t actual_release_ns;
  std::int64_t deadline_ns;
  std::optional<std::int64_t> ttl_expiry_ns;
  std::int64_t forecast_release_ns;
  std::int64_t forecast_deadline_ns;
  std::optional<std::int64_t> forecast_observed_at_ns;
};

struct TimestampValues {
  std::uint64_t release_ns;
  std::uint64_t actual_release_ns;
  std::uint64_t deadline_ns;
  std::optional<std::uint64_t> ttl_expiry_ns;
  std::uint64_t forecast_release_ns;
  std::uint64_t forecast_deadline_ns;
  std::optional<std::uint64_t> forecast_observed_at_ns;
};

class TimestampIssuer;
class VehicleServiceFramework;

struct TimestampJobIdentity {
  zonalsdv::common::JobId id;
  std::uint64_t forecast_index;
};

class TimestampCapability {
 public:
  TimestampCapability(const TimestampCapability&) = default;
  TimestampCapability& operator=(const TimestampCapability&) = delete;
  [[nodiscard]] const TimestampValues& values() const noexcept { return values_; }

 private:
  friend class TimestampIssuer;
  friend class VehicleServiceFramework;
  enum class Kind { Legacy, Forecast, Event };
  TimestampCapability(TimestampValues values, std::shared_ptr<const void> identity,
                      std::uint64_t generation, Kind kind = Kind::Legacy,
                      std::shared_ptr<const TimestampJobIdentity> plan_binding = {})
      : values_(values), identity_(std::move(identity)), generation_(generation),
        kind_(kind), plan_binding_(std::move(plan_binding)) {}
  const TimestampValues values_;
  const std::shared_ptr<const void> identity_;
  const std::uint64_t generation_;
  const Kind kind_;
  const std::shared_ptr<const TimestampJobIdentity> plan_binding_;
};

struct TimestampPlanOffsets {
  std::int64_t release_ns;
  std::int64_t deadline_ns;
  std::optional<std::int64_t> ttl_expiry_ns;
};

class TimestampOrigin {
 public:
  TimestampOrigin(const TimestampOrigin&) = default;
 private:
  friend class VehicleServiceFramework;
  friend class TimestampIssuer;
  explicit TimestampOrigin(TimestampCapability capability) : capability_(std::move(capability)) {}
  const TimestampCapability capability_;
};

class TimestampPlan {
 public:
  TimestampPlan(const TimestampPlan&) = default;
  [[nodiscard]] const TimestampCapability& forecast() const noexcept { return forecast_; }
 private:
  friend class TimestampIssuer;
  explicit TimestampPlan(TimestampCapability forecast)
      : forecast_(std::move(forecast)), consumed_(std::make_shared<bool>(false)) {}
  const TimestampCapability forecast_;
  const std::shared_ptr<bool> consumed_;
};

enum class TimestampIssueStatus { Issued, InvalidOffsets, ClockFailure, Exhausted };

struct TimestampIssueResult {
  TimestampIssueStatus status;
  std::optional<TimestampCapability> capability;
};

class TimestampIssuer {
 public:
  explicit TimestampIssuer(std::function<std::uint64_t()> clock);
  TimestampIssuer(const TimestampIssuer&) = delete;
  TimestampIssuer& operator=(const TimestampIssuer&) = delete;
  [[nodiscard]] std::optional<TimestampCapability> issue(const TimestampOffsets& offsets);
  [[nodiscard]] TimestampIssueResult issue_with_status(const TimestampOffsets& offsets);
  [[nodiscard]] bool verify(const std::optional<TimestampCapability>& capability,
                            const TimestampValues& values) const noexcept;
  void advance_epoch() noexcept;

 private:
  friend class VehicleServiceFramework;
  [[nodiscard]] std::optional<TimestampPlan> plan(const TimestampOrigin& origin,
      const TimestampPlanOffsets& offsets, const TimestampJobIdentity& job);
  [[nodiscard]] TimestampIssueResult event(const TimestampPlan& plan);
  std::function<std::uint64_t()> clock_;
  std::shared_ptr<const void> identity_;
  std::uint64_t generation_{0};
  bool exhausted_{false};
  std::optional<std::uint64_t> last_sample_;
  std::set<std::tuple<std::string, std::string, std::uint64_t>> planned_jobs_;
  std::set<std::uint64_t> planned_indexes_;
};

}
