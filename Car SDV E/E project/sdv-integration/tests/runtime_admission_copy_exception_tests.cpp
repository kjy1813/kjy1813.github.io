#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <new>
#include <set>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

using namespace zonalsdv::sdv;

namespace zonalsdv::sdv {
struct ForecastIndexTestAccess {
  static bool seen(VehicleServiceFramework& runtime, std::uint64_t sequence) {
    std::lock_guard lock(runtime.mutex_);
    return runtime.seen_job_ids_.count(std::make_tuple(std::string{"run"}, std::string{"a"}, sequence)) != 0;
  }
  static bool observed(VehicleServiceFramework& runtime, std::uint64_t index) {
    std::lock_guard lock(runtime.mutex_);
    const auto position = runtime.release_forecast_positions_.find(index);
    return position != runtime.release_forecast_positions_.end() &&
        !runtime.forecast_actual_observed_.empty() && runtime.forecast_actual_observed_[position->second];
  }
};
}

struct HandlerState {
  std::atomic<int> copies_before_fault{-1};
  std::atomic<bool> fail_with_bad_alloc{false};
  std::atomic<bool> fail_with_nonstd{false};
  std::atomic<unsigned> handled{0};
  std::mutex gate;
  std::condition_variable changed;
  bool idle{false};
  bool first_entered{false};
  bool release_first{false};
  bool partial{false};
};

struct CopyThrowingHandler {
  std::shared_ptr<HandlerState> state;

  explicit CopyThrowingHandler(std::shared_ptr<HandlerState> value) : state(std::move(value)) {}
  CopyThrowingHandler(const CopyThrowingHandler& other) : state(other.state) {
    const auto remaining = state->copies_before_fault.load();
    if (remaining >= 0) {
      if (remaining == 0) {
        state->copies_before_fault = -1;
        if (state->fail_with_bad_alloc) throw std::bad_alloc{};
        if (state->fail_with_nonstd) throw 731;
        throw std::runtime_error("handler-copy-failure");
      }
      --state->copies_before_fault;
    }
  }
  void operator()(const RuntimeRequest& request) const {
    ++state->handled;
    if (state->partial && request.release.id.sequence == 0) {
      std::unique_lock lock(state->gate);
      state->first_entered = true;
      state->changed.notify_all();
      assert(state->changed.wait_for(lock, std::chrono::seconds{2}, [&] { return state->release_first; }));
    }
  }
};

int main(int argc, char** argv) {
  assert(argc == 4);
  const std::string_view arm{argv[1]};
  const bool partial = std::string_view{argv[2]} == "partial";
  const bool bad_alloc = std::string_view{argv[3]} == "badalloc";
  const bool nonstd = std::string_view{argv[3]} == "nonstd";
  const bool scalar = arm == "fifo_scalar";
  const bool fifo = scalar || arm == "fifo_batch";
  assert(!scalar || !partial);
  const std::size_t job_count = partial ? 3 : 1;
  const auto caller = std::this_thread::get_id();
  const auto state = std::make_shared<HandlerState>();
  state->partial = partial;
  RuntimeOptions options;
  options.queue_capacity = 3;
  options.tracing_enabled = true;
  options.monotonic_clock = [state, caller] {
    if (std::this_thread::get_id() != caller) {
      std::lock_guard lock(state->gate);
      if (!state->idle) { state->idle = true; state->changed.notify_all(); }
    }
    return std::uint64_t{100};
  };
  if (!fifo) {
    options.policy = SchedulingPolicy::Pcas;
    options.pcas = PcasOptions{ReleaseAwareOptions{100, 100, 1, 100}, 3, 1000};
    if (arm == "l3") options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
  }
  VehicleServiceFramework runtime(options);
  assert(runtime.register_service("svc", CopyThrowingHandler{state}));
  assert(runtime.start_paused());
  std::vector<BatchDispatchItem> items;
  if (fifo) {
    for (std::size_t index = 0; index < job_count; ++index) {
      items.push_back({"svc", {{{"a", index, "run"}, 100, 1000, std::nullopt}, 100, 0, 10, index}});
    }
  } else {
    const auto origin = runtime.issue_timestamp_origin();
    assert(origin);
    std::vector<ReleaseForecast> forecasts;
    for (std::size_t index = 0; index < job_count; ++index) {
      const auto plan = runtime.issue_timestamp_plan(*origin, {0, 900, std::nullopt}, {{"a", index, "run"}, index});
      assert(plan);
      const auto event = runtime.issue_timestamp_event(*plan);
      assert(event);
      forecasts.push_back({100, 1000, 10, index, {"a", index, "run"}, 100, 1000,
                           std::make_shared<const TimestampCapability>(plan->forecast())});
      items.push_back({"svc", {{{"a", index, "run"}, 100, 1000, std::nullopt}, 100, 0, 10, index,
                               {}, std::make_shared<const TimestampCapability>(*event)}});
    }
    assert(runtime.configure_release_forecasts(forecasts, {{"a", "run", 100, 1000, 900, job_count, job_count, 10}}));
  }
  const auto retries = items;
  assert(runtime.release_workers());
  {
    std::unique_lock lock(state->gate);
    assert(state->changed.wait_for(lock, std::chrono::seconds{2}, [&] { return state->idle; }));
  }
  state->fail_with_bad_alloc = bad_alloc;
  state->fail_with_nonstd = nonstd;
  state->copies_before_fault = partial ? 1 : 0;
  bool original_exception = false;
  std::vector<DispatchResult> result;
  try {
    if (scalar) result.push_back(runtime.dispatch("svc", std::move(items[0].request)));
    else result = runtime.dispatch_same_release_batch(std::move(items));
  } catch (const std::runtime_error& error) {
    original_exception = std::string_view{error.what()} == "handler-copy-failure";
  } catch (int value) {
    original_exception = value == 731;
  }
  bool woke = false;
  if (partial) {
    std::unique_lock lock(state->gate);
    woke = state->changed.wait_for(lock, std::chrono::milliseconds{500}, [&] { return state->first_entered; });
  }
  const auto counts = runtime.counts();
  if (counts.released != (partial ? 1U : 0U) || (partial && !woke)) {
    std::fprintf(stderr, "released=%zu queue=%zu prefix_woke=%d\n", counts.released, runtime.queue_depth(), woke);
  }
  assert(original_exception == !bad_alloc);
  if (bad_alloc) {
    assert(result.size() == job_count);
    if (partial) assert(result[0] == DispatchResult::Accepted && result[1] == DispatchResult::AllocationFailure &&
                        result[2] == DispatchResult::NotAttempted);
    else assert(result[0] == DispatchResult::AllocationFailure);
  } else {
    assert(result.empty());
  }
  assert(counts.released == (partial ? 1U : 0U));
  assert(counts.trace_dropped == 0 && runtime.terminal_outcomes().empty());
  assert(!ForecastIndexTestAccess::seen(runtime, partial ? 1 : 0));
  if (!partial) assert(runtime.queue_depth() == 0);
  if (partial) assert(woke && ForecastIndexTestAccess::seen(runtime, 0));
  for (const auto& event : runtime.trace_snapshot()) {
    if (event.stage == TraceStage::Enqueued) assert(event.id.sequence != (partial ? 1U : 0U));
  }
  if (!fifo) {
    assert(!ForecastIndexTestAccess::observed(runtime, partial ? 1 : 0));
    if (partial) assert(!ForecastIndexTestAccess::observed(runtime, 2));
  }
  std::vector<BatchDispatchItem> retry;
  for (std::size_t index = partial ? 1 : 0; index < job_count; ++index) retry.push_back(retries[index]);
  if (scalar) {
    assert(runtime.dispatch("svc", std::move(retry[0].request)) == DispatchResult::Accepted);
  } else {
    const auto retried = runtime.dispatch_same_release_batch(std::move(retry));
    assert(retried.size() == (partial ? 2U : 1U));
    for (const auto value : retried) assert(value == DispatchResult::Accepted);
  }
  if (partial) {
    std::lock_guard lock(state->gate);
    state->release_first = true;
    state->changed.notify_all();
  }
  assert(runtime.wait_idle(std::chrono::seconds{2}));
  if (scalar) {
    assert(runtime.dispatch("svc", retries[0].request) == DispatchResult::DuplicateJob);
  } else {
    const auto duplicate = runtime.dispatch_same_release_batch({retries[partial ? 1 : 0]});
    assert(duplicate.size() == 1 && duplicate[0] == DispatchResult::DuplicateJob);
  }
  runtime.stop();
  const auto final_counts = runtime.counts();
  const auto terminals = runtime.terminal_outcomes();
  assert(final_counts.released == job_count && final_counts.completed_on_time == job_count &&
         final_counts.unfinished_after_drain == 0 && state->handled == job_count &&
         terminals.size() == job_count);
  std::set<std::uint64_t> terminal_ids;
  for (const auto& terminal : terminals) {
    assert(terminal.id.task_id == "a" && terminal.id.run_id == "run" && terminal.id.sequence < job_count &&
           terminal.status == zonalsdv::common::TerminalStatus::CompletedOnTime &&
           !terminal.reason && terminal.terminal_ns == 100 && terminal_ids.insert(terminal.id.sequence).second);
  }
  std::size_t enqueued = 0;
  for (const auto& event : runtime.trace_snapshot()) {
    if (event.stage == TraceStage::Enqueued) {
      assert(event.enqueue_order == event.id.sequence);
      ++enqueued;
    }
  }
  assert(enqueued == job_count);
}
