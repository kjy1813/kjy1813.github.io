#include "rtmlir/runtime/serial_dispatcher.hpp"

namespace rtmlir::runtime {

SerialDispatcher::SerialDispatcher(QueuePolicy policy) noexcept
    : policy_(policy) {}

ScheduleStatus SerialDispatcher::admit(RequestPlan request) {
  if (request.slice_count == 0 ||
      (request.priority != PriorityClass::low &&
       request.priority != PriorityClass::high)) {
    return ScheduleStatus::invalid_plan;
  }
  for (const Request& queued : requests_) {
    if (queued.plan.id == request.id) {
      return ScheduleStatus::duplicate_request;
    }
  }
  requests_.push_back({request, 0});
  return ScheduleStatus::ok;
}

std::size_t SerialDispatcher::select_request() const noexcept {
  std::size_t selected = requests_.size();
  for (std::size_t index = 0; index < requests_.size(); ++index) {
    const Request& request = requests_[index];
    if (request.next_slice == request.plan.slice_count) {
      continue;
    }
    if (policy_ == QueuePolicy::fifo) {
      return index;
    }
    if (request.plan.priority == PriorityClass::high) {
      return index;
    }
    if (selected == requests_.size()) {
      selected = index;
    }
  }
  return selected;
}

std::optional<DispatchDecision> SerialDispatcher::dispatch_if_idle() noexcept {
  if (in_flight_.has_value()) {
    return std::nullopt;
  }
  const std::size_t request_index = select_request();
  if (request_index == requests_.size()) {
    return std::nullopt;
  }
  const Request& request = requests_[request_index];
  in_flight_ = DispatchToken{request.plan.id, request.next_slice};
  return DispatchDecision{*in_flight_};
}

ScheduleStatus SerialDispatcher::complete(DispatchToken token) noexcept {
  if (!in_flight_.has_value()) {
    return ScheduleStatus::no_inflight;
  }
  if (in_flight_->request_id != token.request_id ||
      in_flight_->slice != token.slice) {
    return ScheduleStatus::stale_completion;
  }
  for (Request& request : requests_) {
    if (request.plan.id == token.request_id &&
        request.next_slice == token.slice) {
      ++request.next_slice;
      in_flight_.reset();
      return ScheduleStatus::ok;
    }
  }
  return ScheduleStatus::stale_completion;
}

ScheduleStatus SerialDispatcher::fail(DispatchToken token) noexcept {
  if (!in_flight_.has_value()) {
    return ScheduleStatus::no_inflight;
  }
  if (in_flight_->request_id != token.request_id ||
      in_flight_->slice != token.slice) {
    return ScheduleStatus::stale_completion;
  }
  for (auto request = requests_.begin(); request != requests_.end(); ++request) {
    if (request->plan.id == token.request_id &&
        request->next_slice == token.slice) {
      requests_.erase(request);
      in_flight_.reset();
      return ScheduleStatus::request_failed;
    }
  }
  return ScheduleStatus::stale_completion;
}

bool SerialDispatcher::has_inflight() const noexcept {
  return in_flight_.has_value();
}

bool SerialDispatcher::drained() const noexcept {
  if (in_flight_.has_value()) {
    return false;
  }
  for (const Request& request : requests_) {
    if (request.next_slice != request.plan.slice_count) {
      return false;
    }
  }
  return true;
}

}
