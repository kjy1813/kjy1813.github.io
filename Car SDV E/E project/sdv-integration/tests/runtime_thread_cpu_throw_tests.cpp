#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string_view>

using namespace zonalsdv::sdv;

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string_view mode{argv[1]};
  const unsigned fail_at = mode == "fallback" ? 0 : mode == "start" ? 1 : mode == "completion" ? 2 : 3;
  std::atomic<unsigned> samples{0};
  std::atomic<unsigned> handled{0};
  RuntimeOptions options;
  options.tracing_enabled = true;
  if (mode == "disabled") options.mts_eq_dual_observation = false;
  options.monotonic_clock = [] { return std::uint64_t{100}; };
  options.thread_cpu_clock = [&]() -> std::optional<std::uint64_t> {
    if (samples.fetch_add(1) == fail_at) throw std::runtime_error("cpu clock failed");
    if (mode == "unavailable") return std::nullopt;
    return 7;
  };
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", [&](const RuntimeRequest&) { ++handled; }));
  assert(runtime.start_paused());
  assert(runtime.release_workers());
  RuntimeRequest request{{{"task", 0, "run"}, 100, 200, std::nullopt}, 100, 0};
  assert(runtime.dispatch_same_release_batch({{"svc", request}})[0] == DispatchResult::Accepted);
  assert(runtime.wait_idle(std::chrono::milliseconds{500}));
  const auto counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  const auto trace = runtime.trace_snapshot();
  assert(handled == 1 && counts.completed_on_time == 1 && !counts.clock_failed);
  assert(terminals.size() == 1 && terminals[0].status == zonalsdv::common::TerminalStatus::CompletedOnTime &&
         terminals[0].terminal_ns == 100 && terminals[0].result_delivery_ns == 100);
  const auto expected = mode == "fallback" ? TraceStage::Dequeued :
                        mode == "start" ? TraceStage::Started : TraceStage::CompletedOnTime;
  unsigned missing = 0;
  unsigned present = 0;
  for (const auto& event : trace) {
    if (event.stage == TraceStage::Dequeued || event.stage == TraceStage::Started ||
        event.stage == TraceStage::CompletedOnTime) {
      const bool should_be_missing = mode == "unavailable" || mode == "disabled" ||
          (mode != "valid" && event.stage == expected);
      if (should_be_missing) {
        ++missing;
        assert(!event.thread_cpu_timestamp_ns);
      } else {
        ++present;
        assert(event.thread_cpu_timestamp_ns == 7);
      }
    }
  }
  if (mode == "unavailable" || mode == "disabled") assert(missing == 3 && present == 0);
  else if (mode == "valid") assert(missing == 0 && present == 3);
  else assert(missing == 1 && present == 2);
  assert(samples == (mode == "disabled" ? 0U : 3U));
  runtime.stop();
}
