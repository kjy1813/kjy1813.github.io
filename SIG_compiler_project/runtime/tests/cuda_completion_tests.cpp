#include "rtmlir/runtime/cuda_completion.hpp"

#include <iostream>

namespace {

bool test_event_query_classification() {
  using rtmlir::runtime::CompletionState;
  using rtmlir::runtime::classify_event_query;

  const auto completed = classify_event_query(cudaSuccess);
  if (completed.state != CompletionState::complete ||
      completed.error != cudaSuccess) {
    std::cerr << "successful event query was not classified complete\n";
    return false;
  }

  const auto pending = classify_event_query(cudaErrorNotReady);
  if (pending.state != CompletionState::pending ||
      pending.error != cudaSuccess) {
    std::cerr << "not-ready event query was not classified pending\n";
    return false;
  }

  const auto failed = classify_event_query(cudaErrorLaunchFailure);
  if (failed.state != CompletionState::failed ||
      failed.error != cudaErrorLaunchFailure) {
    std::cerr << "event query failure lost its CUDA error\n";
    return false;
  }
  return true;
}

bool test_uninitialized_event_contract() {
  rtmlir::runtime::CudaCompletionEvent event;
  const auto status = event.query();
  return status.state == rtmlir::runtime::CompletionState::unrecorded &&
         status.error == cudaSuccess &&
         event.record(nullptr) == cudaErrorInvalidResourceHandle;
}

bool test_dispatch_waits_for_completion() {
  using rtmlir::runtime::CompletionState;
  using rtmlir::runtime::CompletionStatus;
  using rtmlir::runtime::PriorityClass;
  using rtmlir::runtime::QueuePolicy;
  using rtmlir::runtime::ScheduleStatus;
  using rtmlir::runtime::SerialDispatcher;

  SerialDispatcher dispatcher(QueuePolicy::fixed_priority);
  if (dispatcher.admit({8, PriorityClass::high, 1}) != ScheduleStatus::ok) {
    return false;
  }
  const auto decision = dispatcher.dispatch_if_idle();
  if (!decision.has_value()) {
    return false;
  }
  const auto stale_failure = rtmlir::runtime::complete_dispatch_if_ready(
      {CompletionState::failed, cudaErrorLaunchFailure}, dispatcher,
      {decision->token.request_id + 1, decision->token.slice});
  if (stale_failure.dispatch_status != ScheduleStatus::stale_completion ||
      !dispatcher.has_inflight()) {
    std::cerr << "stale CUDA failure affected a different in-flight request\n";
    return false;
  }
  const auto pending = rtmlir::runtime::complete_dispatch_if_ready(
      {CompletionState::pending, cudaSuccess}, dispatcher, decision->token);
  const auto failed = rtmlir::runtime::complete_dispatch_if_ready(
      {CompletionState::failed, cudaErrorLaunchFailure}, dispatcher,
      decision->token);
  if (pending.dispatch_status.has_value() ||
      failed.dispatch_status != ScheduleStatus::request_failed ||
      failed.completion.error != cudaErrorLaunchFailure ||
      dispatcher.has_inflight() || !dispatcher.drained()) {
    std::cerr << "pending and failed event states produced invalid transitions\n";
    return false;
  }

  if (dispatcher.admit({9, PriorityClass::high, 1}) != ScheduleStatus::ok) {
    std::cerr << "dispatcher rejected request after prior request failure\n";
    return false;
  }
  const auto next = dispatcher.dispatch_if_idle();
  if (!next.has_value()) {
    return false;
  }
  const auto completed = rtmlir::runtime::complete_dispatch_if_ready(
      {CompletionState::complete, cudaSuccess}, dispatcher, next->token);
  return completed.dispatch_status == ScheduleStatus::ok &&
         dispatcher.drained();
}

}

int main() {
  if (!test_event_query_classification() ||
      !test_uninitialized_event_contract() ||
      !test_dispatch_waits_for_completion()) {
    return 1;
  }
  std::cout << "CUDA completion status tests passed\n";
  return 0;
}
