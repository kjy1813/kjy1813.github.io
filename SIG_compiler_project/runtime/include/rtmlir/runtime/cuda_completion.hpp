#pragma once

#include <cuda_runtime_api.h>

#include <optional>

#include "rtmlir/runtime/serial_dispatcher.hpp"

namespace rtmlir::runtime {

enum class CompletionState { unrecorded, pending, complete, failed };

struct CompletionStatus final {
  CompletionState state;
  cudaError_t error;
};

struct DispatchCompletionResult final {
  CompletionStatus completion;
  std::optional<ScheduleStatus> dispatch_status;
};

[[nodiscard]] CompletionStatus classify_event_query(cudaError_t result) noexcept;
[[nodiscard]] DispatchCompletionResult complete_dispatch_if_ready(
    CompletionStatus completion, SerialDispatcher& dispatcher,
    DispatchToken token) noexcept;

class CudaCompletionEvent final {
 public:
  CudaCompletionEvent() = default;
  ~CudaCompletionEvent();

  CudaCompletionEvent(const CudaCompletionEvent&) = delete;
  CudaCompletionEvent& operator=(const CudaCompletionEvent&) = delete;

  [[nodiscard]] cudaError_t initialize() noexcept;
  [[nodiscard]] cudaError_t record(cudaStream_t stream) noexcept;
  [[nodiscard]] CompletionStatus query() const noexcept;

 private:
  cudaEvent_t event_{};
  bool recorded_{false};
};

}
