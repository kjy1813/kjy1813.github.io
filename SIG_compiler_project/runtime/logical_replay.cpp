#include "rtmlir/runtime/logical_replay.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <optional>

namespace rtmlir::runtime {
namespace {

struct PreparedRequest final {
  LogicalTime absolute_deadline;
  std::vector<LogicalDuration> costs;
};

struct ActiveSlice final {
  DispatchToken token;
  LogicalTime completion;
};

bool valid_priority(PriorityClass priority) noexcept {
  return priority == PriorityClass::low || priority == PriorityClass::high;
}

bool valid_policy(QueuePolicy policy) noexcept {
  return policy == QueuePolicy::fifo ||
         policy == QueuePolicy::fixed_priority;
}

bool valid_variant(VariantMode variant) noexcept {
  return variant == VariantMode::unsliced ||
         variant == VariantMode::fixed_slices;
}

bool checked_add(std::uint64_t lhs, std::uint64_t rhs,
                 std::uint64_t& sum) noexcept {
  if (lhs > std::numeric_limits<std::uint64_t>::max() - rhs) {
    return false;
  }
  sum = lhs + rhs;
  return true;
}

ReplayStatus prepare_requests(const std::vector<ArrivalSpec>& arrivals,
                              VariantMode variant,
                              std::vector<PreparedRequest>& prepared,
                              std::map<RequestId, std::size_t>& by_id) {
  prepared.reserve(arrivals.size());
  for (const ArrivalSpec& arrival : arrivals) {
    LogicalTime deadline = 0;
    if (!valid_priority(arrival.priority) || arrival.relative_deadline == 0 ||
        arrival.fixed_slice_costs.empty() ||
        !checked_add(arrival.release, arrival.relative_deadline, deadline) ||
        arrival.fixed_slice_costs.size() >
            std::numeric_limits<SliceOrdinal>::max() ||
        by_id.find(arrival.id) != by_id.end()) {
      return ReplayStatus::invalid_trace;
    }
    LogicalDuration total_cost = 0;
    for (const LogicalDuration cost : arrival.fixed_slice_costs) {
      if (cost == 0 || !checked_add(total_cost, cost, total_cost)) {
        return ReplayStatus::invalid_trace;
      }
    }
    std::vector<LogicalDuration> costs = arrival.fixed_slice_costs;
    if (variant == VariantMode::unsliced) {
      costs.assign(1, total_cost);
    }
    by_id.emplace(arrival.id, prepared.size());
    prepared.push_back({deadline, std::move(costs)});
  }
  return ReplayStatus::ok;
}

}

ReplayStatus replay_logical(const std::vector<ArrivalSpec>& arrivals,
                            LogicalReplayConfig config,
                            ReplayResult& result) {
  if (!valid_policy(config.policy) || !valid_variant(config.variant)) {
    return ReplayStatus::invalid_trace;
  }

  std::vector<PreparedRequest> prepared;
  std::map<RequestId, std::size_t> by_id;
  const ReplayStatus preparation =
      prepare_requests(arrivals, config.variant, prepared, by_id);
  if (preparation != ReplayStatus::ok) {
    return preparation;
  }

  std::vector<const ArrivalSpec*> ordered;
  ordered.reserve(arrivals.size());
  for (const ArrivalSpec& arrival : arrivals) {
    ordered.push_back(&arrival);
  }
  std::stable_sort(ordered.begin(), ordered.end(),
                   [](const ArrivalSpec* lhs, const ArrivalSpec* rhs) {
                     return lhs->release < rhs->release;
                   });

  ReplayResult replay;
  SerialDispatcher dispatcher(config.policy);
  std::optional<ActiveSlice> active;
  std::size_t next_arrival = 0;
  LogicalTime now = 0;

  while (next_arrival < ordered.size() || active.has_value() ||
         !dispatcher.drained()) {
    if (active.has_value() && next_arrival < ordered.size()) {
      now = std::min(active->completion, ordered[next_arrival]->release);
    } else if (active.has_value()) {
      now = active->completion;
    } else if (next_arrival < ordered.size()) {
      now = ordered[next_arrival]->release;
    } else {
      return ReplayStatus::invalid_trace;
    }

    if (active.has_value() && active->completion == now) {
      const DispatchToken token = active->token;
      replay.events.push_back(
          {now, ModelEventKind::slice_complete, token.request_id, token.slice});
      if (dispatcher.complete(token) != ScheduleStatus::ok) {
        return ReplayStatus::invalid_trace;
      }
      const PreparedRequest& request = prepared[by_id.at(token.request_id)];
      if (static_cast<std::size_t>(token.slice) + 1 == request.costs.size()) {
        replay.events.push_back(
            {now, ModelEventKind::request_complete, token.request_id, token.slice});
        replay.outcomes.push_back(
            {token.request_id, now, now > request.absolute_deadline});
      }
      active.reset();
    }

    while (next_arrival < ordered.size() &&
           ordered[next_arrival]->release == now) {
      const ArrivalSpec& arrival = *ordered[next_arrival++];
      const PreparedRequest& request = prepared[by_id.at(arrival.id)];
      const auto slice_count = static_cast<SliceOrdinal>(request.costs.size());
      if (dispatcher.admit({arrival.id, arrival.priority, slice_count}) !=
          ScheduleStatus::ok) {
        return ReplayStatus::invalid_trace;
      }
      replay.events.push_back({now, ModelEventKind::arrival, arrival.id, 0});
    }

    if (!active.has_value()) {
      const auto decision = dispatcher.dispatch_if_idle();
      if (decision.has_value()) {
        const DispatchToken token = decision->token;
        const LogicalDuration cost =
            prepared[by_id.at(token.request_id)].costs[token.slice];
        LogicalTime completion = 0;
        if (!checked_add(now, cost, completion)) {
          return ReplayStatus::time_overflow;
        }
        replay.events.push_back(
            {now, ModelEventKind::dispatch, token.request_id, token.slice});
        active = ActiveSlice{token, completion};
      }
    }
  }

  result = std::move(replay);
  return ReplayStatus::ok;
}

}
