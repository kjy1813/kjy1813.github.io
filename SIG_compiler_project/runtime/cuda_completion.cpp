#include "rtmlir/runtime/cuda_completion.hpp"

namespace rtmlir::runtime {

CompletionStatus classify_event_query(cudaError_t result) noexcept {
  if (result == cudaSuccess) {
    return {CompletionState::complete, cudaSuccess};
  }
  if (result == cudaErrorNotReady) {
    return {CompletionState::pending, cudaSuccess};
  }
  return {CompletionState::failed, result};
}

DispatchCompletionResult complete_dispatch_if_ready(
    CompletionStatus completion, SerialDispatcher& dispatcher,
    DispatchToken token) noexcept {
  if (completion.state == CompletionState::pending ||
      completion.state == CompletionState::unrecorded) {
    return {completion, std::nullopt};
  }
  if (completion.state == CompletionState::failed) {
    return {completion, dispatcher.fail(token)};
  }
  return {completion, dispatcher.complete(token)};
}

CudaCompletionEvent::~CudaCompletionEvent() {
  if (event_ != nullptr) {
    static_cast<void>(cudaEventDestroy(event_));
  }
}

cudaError_t CudaCompletionEvent::initialize() noexcept {
  if (event_ != nullptr) {
    return cudaSuccess;
  }
  cudaEvent_t created{};
  const cudaError_t result =
      cudaEventCreateWithFlags(&created, cudaEventDisableTiming);
  if (result == cudaSuccess) {
    event_ = created;
  }
  return result;
}

cudaError_t CudaCompletionEvent::record(cudaStream_t stream) noexcept {
  if (event_ == nullptr) {
    return cudaErrorInvalidResourceHandle;
  }
  if (recorded_) {
    const CompletionStatus previous = query();
    if (previous.state == CompletionState::pending) {
      return cudaErrorNotReady;
    }
    if (previous.state == CompletionState::failed) {
      return previous.error;
    }
  }

  recorded_ = false;
  const cudaError_t result = cudaEventRecord(event_, stream);
  if (result == cudaSuccess) {
    recorded_ = true;
  }
  return result;
}

CompletionStatus CudaCompletionEvent::query() const noexcept {
  if (!recorded_) {
    return {CompletionState::unrecorded, cudaSuccess};
  }
  return classify_event_query(cudaEventQuery(event_));
}

}
