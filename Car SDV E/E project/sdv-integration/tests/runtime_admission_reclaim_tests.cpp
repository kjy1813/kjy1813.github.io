#include "sdv/runtime.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <limits>
#include <mutex>
#include <optional>
#include <thread>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TerminalReason;
using zonalsdv::common::TerminalStatus;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::monotonic_now_ns;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

RuntimeRequest request(const std::uint64_t sequence,
                       const std::optional<std::uint64_t> ttl = std::nullopt) {
  const auto now = monotonic_now_ns();
  return RuntimeRequest{
      JobRelease{JobId{"control", sequence, "reclaim-run"}, now,
                 std::numeric_limits<std::uint64_t>::max(), ttl},
      now, 0};
}

void test_expired_pending_entry_is_reclaimed_before_capacity_check() {
  RuntimeOptions options;
  options.worker_count = 1;
  options.queue_capacity = 1;
  VehicleServiceFramework runtime(options);
  std::mutex gate_mutex;
  std::condition_variable gate_changed;
  bool blocker_started = false;
  bool release_blocker = false;
  check(runtime.register_service("control", [&](const RuntimeRequest& item) {
          if (item.release.id.sequence != 0) return;
          std::unique_lock lock(gate_mutex);
          blocker_started = true;
          gate_changed.notify_all();
          gate_changed.wait(lock, [&] { return release_blocker; });
        }) && runtime.start(),
        "expired-capacity reclaim fixture starts");
  check(runtime.dispatch("control", request(0)) == DispatchResult::Accepted,
        "blocking job occupies the worker");
  {
    std::unique_lock lock(gate_mutex);
    check(gate_changed.wait_for(lock, std::chrono::seconds{2},
                                [&] { return blocker_started; }),
          "blocking job reaches handler");
  }
  const auto expiring_now = monotonic_now_ns();
  check(runtime.dispatch("control", request(1, expiring_now + 20'000'000)) ==
            DispatchResult::Accepted,
        "expiring job fills the pending queue");
  std::this_thread::sleep_for(std::chrono::milliseconds{30});
  check(runtime.dispatch("control", request(2)) == DispatchResult::Accepted,
        "admission terminally reclaims expired pending work before capacity");
  {
    std::lock_guard lock(gate_mutex);
    release_blocker = true;
  }
  gate_changed.notify_all();
  check(runtime.wait_idle(std::chrono::seconds{2}),
        "reclaimed-capacity fixture drains");
  runtime.stop();

  const auto counts = runtime.counts();
  const auto outcomes = runtime.terminal_outcomes();
  bool expiry_found = false;
  for (const auto& outcome : outcomes) {
    expiry_found = expiry_found ||
        (outcome.id.sequence == 1 && outcome.status == TerminalStatus::Expired &&
         outcome.reason == TerminalReason::TtlExpiredBeforeWork);
  }
  check(counts.released == 3 && counts.expired_before_work == 1 &&
            counts.queue_full == 0 && counts.completed_on_time == 2 &&
            outcomes.size() == 3 && expiry_found,
        "capacity reclaim preserves exactly-once terminal and count invariants");
}

}

int main() {
  test_expired_pending_entry_is_reclaimed_before_capacity_check();
  return failures == 0 ? 0 : 1;
}
