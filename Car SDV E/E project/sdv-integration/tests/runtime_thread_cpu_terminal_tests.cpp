#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string_view>

using namespace zonalsdv::sdv;

struct Observation {
  RuntimeCounts counts;
  zonalsdv::common::TerminalOutcome terminal;
  unsigned handled;
};

Observation run(std::string_view mode, bool throwing_cpu) {
  std::atomic<std::uint64_t> now{100};
  std::atomic<unsigned> handled{0};
  RuntimeOptions options;
  options.tracing_enabled = true;
  options.monotonic_clock = [&now] { return now.load(); };
  options.thread_cpu_clock = [throwing_cpu]() -> std::optional<std::uint64_t> {
    if (throwing_cpu) throw std::runtime_error("cpu unavailable");
    return std::nullopt;
  };
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) {
    ++handled;
    if (mode == "handler") throw std::runtime_error("handler failed");
    now = mode == "late" ? 201 : 150;
  }));
  assert(runtime.start_paused());
  assert(runtime.release_workers());
  const std::optional<std::uint64_t> ttl = mode == "expiry" ? std::optional<std::uint64_t>{150} : std::nullopt;
  RuntimeRequest request{{{"task", 0, "run"}, 100, 200, ttl}, 100, 0};
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  const auto terminals = runtime.terminal_outcomes();
  assert(terminals.size() == 1 && handled == 1 && !runtime.counts().clock_failed);
  runtime.stop();
  return {runtime.counts(), terminals[0], handled.load()};
}

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  const auto reference = run(mode, false);
  const auto throwing = run(mode, true);
  assert(reference.handled == throwing.handled &&
         reference.terminal.status == throwing.terminal.status &&
         reference.terminal.reason == throwing.terminal.reason &&
         reference.terminal.terminal_ns == throwing.terminal.terminal_ns &&
         reference.terminal.work_completion_ns == throwing.terminal.work_completion_ns &&
         reference.terminal.result_delivery_ns == throwing.terminal.result_delivery_ns &&
         reference.counts.deadline_miss_count == throwing.counts.deadline_miss_count &&
         reference.counts.handler_failures == throwing.counts.handler_failures);
  if (mode == "handler") {
    assert(throwing.terminal.reason == zonalsdv::common::TerminalReason::HandlerFailed &&
           throwing.counts.handler_failures == 1);
  } else if (mode == "expiry") {
    assert(throwing.terminal.reason == zonalsdv::common::TerminalReason::TtlExpiredAfterWork &&
           throwing.counts.expired_after_work == 1);
  } else {
    assert(throwing.terminal.status == zonalsdv::common::TerminalStatus::Late && throwing.counts.late == 1);
  }
}
