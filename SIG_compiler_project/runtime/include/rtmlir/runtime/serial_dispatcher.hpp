#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace rtmlir::runtime {

using RequestId = std::uint64_t;
using SliceOrdinal = std::uint32_t;

enum class PriorityClass : std::uint8_t { low, high };
enum class QueuePolicy : std::uint8_t { fifo, fixed_priority };

struct RequestPlan final {
  RequestId id;
  PriorityClass priority;
  SliceOrdinal slice_count;
};

struct DispatchToken final {
  RequestId request_id;
  SliceOrdinal slice;
};

struct DispatchDecision final {
  DispatchToken token;
};

enum class ScheduleStatus : std::uint8_t {
  ok,
  invalid_plan,
  duplicate_request,
  no_inflight,
  stale_completion,
  request_failed,
};

class SerialDispatcher final {
 public:
  explicit SerialDispatcher(QueuePolicy policy) noexcept;

  [[nodiscard]] ScheduleStatus admit(RequestPlan request);
  [[nodiscard]] std::optional<DispatchDecision> dispatch_if_idle() noexcept;
  [[nodiscard]] ScheduleStatus complete(DispatchToken token) noexcept;
  [[nodiscard]] ScheduleStatus fail(DispatchToken token) noexcept;
  [[nodiscard]] bool has_inflight() const noexcept;
  [[nodiscard]] bool drained() const noexcept;

 private:
  struct Request final {
    RequestPlan plan;
    SliceOrdinal next_slice;
  };

  [[nodiscard]] std::size_t select_request() const noexcept;

  QueuePolicy policy_;
  std::vector<Request> requests_;
  std::optional<DispatchToken> in_flight_;
};

}
