#pragma once

#include "rtmlir/runtime/serial_dispatcher.hpp"

#include <cstdint>
#include <vector>

namespace rtmlir::runtime {

using LogicalTime = std::uint64_t;
using LogicalDuration = std::uint64_t;

struct ArrivalSpec final {
  RequestId id;
  LogicalTime release;
  LogicalDuration relative_deadline;
  PriorityClass priority;
  std::vector<LogicalDuration> fixed_slice_costs;
};

enum class VariantMode : std::uint8_t { unsliced, fixed_slices };
enum class ReplayStatus : std::uint8_t { ok, invalid_trace, time_overflow };
enum class ModelEventKind : std::uint8_t {
  arrival,
  dispatch,
  slice_complete,
  request_complete,
};

struct LogicalReplayConfig final {
  QueuePolicy policy;
  VariantMode variant;
};

struct ModelEvent final {
  LogicalTime time;
  ModelEventKind kind;
  RequestId request_id;
  SliceOrdinal slice;
};

struct RequestOutcome final {
  RequestId request_id;
  LogicalTime completion_time;
  bool modeled_deadline_miss;
};

struct ReplayResult final {
  std::vector<ModelEvent> events;
  std::vector<RequestOutcome> outcomes;
};

[[nodiscard]] ReplayStatus replay_logical(
    const std::vector<ArrivalSpec>& arrivals, LogicalReplayConfig config,
    ReplayResult& result);

}
