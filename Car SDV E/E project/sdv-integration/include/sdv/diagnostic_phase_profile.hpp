#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace zonalsdv::sdv::diagnostic {

enum class Phase : std::size_t {
  Dispatch, TtlScan, QueueCopy, ForecastIndex, Policy, Edf, ForcedDefer,
  ForecastPreparation, Risk, Simulation, DispatchTelemetry, Trace, Count
};

struct Counter {
  std::atomic<std::uint64_t> calls{0}, inclusive_ns{0}, exclusive_ns{0}, invalid{0};
};

inline std::array<Counter, static_cast<std::size_t>(Phase::Count)> counters{};
inline constexpr std::array<const char*, static_cast<std::size_t>(Phase::Count)> names{
    "dispatch", "ttl_scan", "queue_copy", "forecast_index", "policy", "edf",
    "forced_defer", "forecast_preparation", "risk", "simulation", "dispatch_telemetry", "trace"};

inline void print_counters() noexcept {
  for (std::size_t i = 0; i < counters.size(); ++i) {
    const auto& c = counters[i];
    std::fprintf(stderr, "SDV_PHASE %s calls=%llu inclusive_ns=%llu exclusive_ns=%llu invalid=%llu\n",
                 names[i], static_cast<unsigned long long>(c.calls.load()),
                 static_cast<unsigned long long>(c.inclusive_ns.load()),
                 static_cast<unsigned long long>(c.exclusive_ns.load()),
                 static_cast<unsigned long long>(c.invalid.load()));
  }
}

class Scope;
inline thread_local Scope* current_scope = nullptr;

class Scope {
 public:
  explicit Scope(Phase phase) noexcept
      : phase_(phase), parent_(current_scope), start_(Clock::now()) {
    static const bool registered = std::atexit(print_counters) == 0;
    (void)registered;
    current_scope = this;
  }
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;
  ~Scope() noexcept {
    const auto end = Clock::now();
    current_scope = parent_;
    auto& counter = counters[static_cast<std::size_t>(phase_)];
    counter.calls.fetch_add(1, std::memory_order_relaxed);
    if (end < start_) valid_ = false;
    const auto elapsed = valid_ ? std::chrono::duration_cast<std::chrono::nanoseconds>(end - start_).count() : 0;
    if (elapsed < 0 || static_cast<std::uint64_t>(elapsed) < children_) valid_ = false;
    if (!valid_) {
      counter.invalid.fetch_add(1, std::memory_order_relaxed);
      if (parent_ != nullptr) parent_->valid_ = false;
      return;
    }
    const auto duration = static_cast<std::uint64_t>(elapsed);
    counter.inclusive_ns.fetch_add(duration, std::memory_order_relaxed);
    counter.exclusive_ns.fetch_add(duration - children_, std::memory_order_relaxed);
    if (parent_ != nullptr) parent_->children_ += duration;
  }

 private:
  using Clock = std::chrono::steady_clock;
  Phase phase_;
  Scope* parent_;
  Clock::time_point start_;
  std::uint64_t children_{0};
  bool valid_{true};
};
}

#define SDV_PROFILE_JOIN_IMPL(a, b) a##b
#define SDV_PROFILE_JOIN(a, b) SDV_PROFILE_JOIN_IMPL(a, b)
#define SDV_PROFILE_SCOPE(name) \
  ::zonalsdv::sdv::diagnostic::Scope SDV_PROFILE_JOIN(sdv_profile_scope_, __LINE__)(::zonalsdv::sdv::diagnostic::Phase::name)
