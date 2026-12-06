#include "rtmlir/runtime/logical_replay.hpp"
#include "rtmlir/runtime/serial_dispatcher.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <tuple>
#include <vector>

namespace {

using rtmlir::runtime::ArrivalSpec;
using rtmlir::runtime::LogicalReplayConfig;
using rtmlir::runtime::ModelEventKind;
using rtmlir::runtime::PriorityClass;
using rtmlir::runtime::QueuePolicy;
using rtmlir::runtime::ReplayResult;
using rtmlir::runtime::ReplayStatus;
using rtmlir::runtime::SerialDispatcher;
using rtmlir::runtime::VariantMode;

bool require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << message << '\n';
  }
  return condition;
}

using DispatchObservation = std::tuple<std::uint64_t, std::uint64_t,
                                       std::uint32_t>;

std::vector<DispatchObservation> dispatches(const ReplayResult& replay) {
  std::vector<DispatchObservation> result;
  for (const auto& event : replay.events) {
    if (event.kind == ModelEventKind::dispatch) {
      result.emplace_back(event.time, event.request_id, event.slice);
    }
  }
  return result;
}

bool modeled_miss(const ReplayResult& replay, std::uint64_t request_id) {
  for (const auto& outcome : replay.outcomes) {
    if (outcome.request_id == request_id) {
      return outcome.modeled_deadline_miss;
    }
  }
  return false;
}

bool test_serial_dispatch_contract() {
  SerialDispatcher dispatcher(QueuePolicy::fixed_priority);
  if (!require(dispatcher.admit({1, PriorityClass::low, 2}) ==
                   rtmlir::runtime::ScheduleStatus::ok,
               "valid request rejected") ||
      !require(dispatcher.admit({1, PriorityClass::high, 1}) ==
                   rtmlir::runtime::ScheduleStatus::duplicate_request,
               "duplicate request accepted") ||
      !require(dispatcher.admit({2, PriorityClass::high, 0}) ==
                   rtmlir::runtime::ScheduleStatus::invalid_plan,
               "zero-slice plan accepted")) {
    return false;
  }

  const auto first = dispatcher.dispatch_if_idle();
  if (!require(first.has_value() && first->token.request_id == 1 &&
                   first->token.slice == 0,
               "unexpected first dispatch") ||
      !require(!dispatcher.dispatch_if_idle().has_value(),
               "dispatcher exceeded one in-flight slice") ||
      !require(dispatcher.complete({1, 1}) ==
                   rtmlir::runtime::ScheduleStatus::stale_completion,
               "stale completion accepted")) {
    return false;
  }
  if (!require(dispatcher.complete(first->token) ==
                   rtmlir::runtime::ScheduleStatus::ok,
               "matching completion rejected") ||
      !require(dispatcher.complete(first->token) ==
                   rtmlir::runtime::ScheduleStatus::no_inflight,
               "duplicate completion accepted")) {
    return false;
  }
  const auto second = dispatcher.dispatch_if_idle();
  if (!require(second.has_value() && second->token.request_id == 1 &&
                   second->token.slice == 1,
               "request slice cursor did not advance on completion") ||
      !require(dispatcher.complete(second->token) ==
                   rtmlir::runtime::ScheduleStatus::ok,
               "final completion rejected")) {
    return false;
  }
  return require(dispatcher.drained(), "completed dispatcher is not drained");
}

bool test_fixed_slice_boundary_priority() {
  const std::vector<ArrivalSpec> arrivals{
      {10, 0, 100, PriorityClass::low, {5, 5, 5, 5}},
      {20, 6, 10, PriorityClass::high, {2}},
  };
  ReplayResult replay;
  ReplayResult fifo_unsliced;
  ReplayResult priority_unsliced;
  if (!require(rtmlir::runtime::replay_logical(
                   arrivals, {QueuePolicy::fifo, VariantMode::unsliced},
                   fifo_unsliced) == ReplayStatus::ok,
               "FIFO unsliced replay failed") ||
      !require(rtmlir::runtime::replay_logical(
                   arrivals,
                   {QueuePolicy::fixed_priority, VariantMode::unsliced},
                   priority_unsliced) == ReplayStatus::ok,
               "priority unsliced replay failed")) {
    return false;
  }
  const std::vector<DispatchObservation> unsliced_expected{
      {0, 10, 0}, {20, 20, 0}};
  if (!require(dispatches(fifo_unsliced) == unsliced_expected,
               "FIFO unsliced baseline changed LP blocking") ||
      !require(dispatches(priority_unsliced) == unsliced_expected,
               "host priority reordered an already-running unsliced request") ||
      !require(modeled_miss(fifo_unsliced, 20) &&
                   modeled_miss(priority_unsliced, 20),
               "unsliced modeled HP deadline outcome is incorrect")) {
    return false;
  }

  const LogicalReplayConfig config{QueuePolicy::fixed_priority,
                                   VariantMode::fixed_slices};
  if (!require(rtmlir::runtime::replay_logical(arrivals, config, replay) ==
                   ReplayStatus::ok,
               "fixed-slice replay failed")) {
    return false;
  }
  const std::vector<DispatchObservation> expected{
      {0, 10, 0}, {5, 10, 1}, {10, 20, 0}, {12, 10, 2}, {17, 10, 3}};
  return require(dispatches(replay) == expected,
                 "high-priority request missed the next slice boundary") &&
         require(!modeled_miss(replay, 20),
                 "sliced modeled HP request missed its logical deadline");
}

bool test_same_time_priority_and_unsliced_baseline() {
  const std::vector<ArrivalSpec> same_time{
      {1, 0, 100, PriorityClass::low, {5}},
      {2, 0, 100, PriorityClass::high, {1}},
  };
  ReplayResult fifo;
  ReplayResult priority;
  if (!require(rtmlir::runtime::replay_logical(
                   same_time, {QueuePolicy::fifo, VariantMode::unsliced}, fifo) ==
                   ReplayStatus::ok,
               "FIFO replay failed") ||
      !require(rtmlir::runtime::replay_logical(
                   same_time,
                   {QueuePolicy::fixed_priority, VariantMode::unsliced},
                   priority) == ReplayStatus::ok,
               "priority replay failed")) {
    return false;
  }
  if (!require(dispatches(fifo) ==
                   std::vector<DispatchObservation>{{0, 1, 0}, {5, 2, 0}},
               "FIFO did not preserve same-time arrival order") ||
      !require(dispatches(priority) ==
                   std::vector<DispatchObservation>{{0, 2, 0}, {1, 1, 0}},
               "fixed priority did not choose HP first")) {
    return false;
  }

  const std::vector<ArrivalSpec> boundary{
      {3, 0, 100, PriorityClass::low, {5, 5}},
      {4, 5, 100, PriorityClass::high, {1}},
  };
  ReplayResult boundary_replay;
  if (!require(rtmlir::runtime::replay_logical(
                   boundary,
                   {QueuePolicy::fixed_priority, VariantMode::fixed_slices},
                   boundary_replay) == ReplayStatus::ok,
               "boundary-arrival replay failed")) {
    return false;
  }
  return require(dispatches(boundary_replay) ==
                     std::vector<DispatchObservation>{{0, 3, 0}, {5, 4, 0},
                                                      {6, 3, 1}},
                 "same-time arrival was not eligible at completion boundary");
}

bool test_invalid_trace_and_determinism() {
  ReplayResult first;
  ReplayResult second;
  const std::vector<ArrivalSpec> arrivals{
      {7, 2, 50, PriorityClass::low, {3, 4}},
      {8, 4, 10, PriorityClass::high, {2}},
  };
  const LogicalReplayConfig config{QueuePolicy::fixed_priority,
                                   VariantMode::fixed_slices};
  if (!require(rtmlir::runtime::replay_logical(arrivals, config, first) ==
                   ReplayStatus::ok,
               "first deterministic replay failed") ||
      !require(rtmlir::runtime::replay_logical(arrivals, config, second) ==
                   ReplayStatus::ok,
               "second deterministic replay failed") ||
      !require(first.events.size() == second.events.size(),
               "replays produced different event counts")) {
    return false;
  }
  for (std::size_t index = 0; index < first.events.size(); ++index) {
    const auto& lhs = first.events[index];
    const auto& rhs = second.events[index];
    if (!require(std::tie(lhs.time, lhs.kind, lhs.request_id, lhs.slice) ==
                     std::tie(rhs.time, rhs.kind, rhs.request_id, rhs.slice),
                 "replay event stream was not deterministic")) {
      return false;
    }
  }

  const std::vector<ArrivalSpec> zero_cost{
      {9, 0, 10, PriorityClass::high, {0}},
  };
  const std::vector<ArrivalSpec> duplicate_ids{
      {9, 0, 10, PriorityClass::high, {1}},
      {9, 1, 10, PriorityClass::low, {1}},
  };
  const auto max_time = std::numeric_limits<std::uint64_t>::max();
  const std::vector<ArrivalSpec> completion_overflow{
      {11, max_time - 1, 1, PriorityClass::high, {2}},
  };
  const std::vector<ArrivalSpec> deadline_overflow{
      {12, max_time, 1, PriorityClass::high, {1}},
  };
  const std::vector<ArrivalSpec> deadline_equality{
      {13, 0, 5, PriorityClass::high, {5}},
  };
  ReplayResult equality_result;
  return require(rtmlir::runtime::replay_logical(zero_cost, config, second) ==
                     ReplayStatus::invalid_trace,
                 "zero-duration slice accepted") &&
         require(rtmlir::runtime::replay_logical(duplicate_ids, config,
                                                 second) ==
                     ReplayStatus::invalid_trace,
                 "duplicate request IDs accepted") &&
         require(rtmlir::runtime::replay_logical(completion_overflow, config,
                                                 second) ==
                     ReplayStatus::time_overflow,
                 "logical completion time overflow was not rejected") &&
         require(rtmlir::runtime::replay_logical(deadline_overflow, config,
                                                 second) ==
                     ReplayStatus::invalid_trace,
                 "absolute deadline overflow was not rejected") &&
         require(rtmlir::runtime::replay_logical(
                     deadline_equality, config, equality_result) ==
                     ReplayStatus::ok &&
                     !modeled_miss(equality_result, 13),
                 "completion exactly at deadline was marked late");
}

}

int main() {
  if (!test_serial_dispatch_contract() ||
      !test_fixed_slice_boundary_priority() ||
      !test_same_time_priority_and_unsliced_baseline() ||
      !test_invalid_trace_and_determinism()) {
    return 1;
  }
  std::cout << "host logical scheduler tests passed\n";
  return 0;
}
