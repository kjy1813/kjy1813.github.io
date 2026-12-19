#include "sdv/runtime.hpp"

#include <iterator>

namespace zonalsdv::sdv {

bool VehicleServiceFramework::precedes(const QueuedRequest& left,
                                       const QueuedRequest& right) const {
  switch (options_.policy) {
    case SchedulingPolicy::Fifo:
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::StaticPriority:
      if (left.request.priority != right.request.priority) {
        return left.request.priority > right.request.priority;
      }
      return left.enqueue_order < right.enqueue_order;
    case SchedulingPolicy::EarliestDeadlineFirst:
      if (left.request.release.deadline_ns != right.request.release.deadline_ns) {
        return left.request.release.deadline_ns < right.request.release.deadline_ns;
      }
      return left.enqueue_order < right.enqueue_order;
  }
  return left.enqueue_order < right.enqueue_order;
}

std::vector<VehicleServiceFramework::QueuedRequest>::iterator
VehicleServiceFramework::next_request() {
  auto selected = queue_.begin();
  for (auto current = std::next(queue_.begin()); current != queue_.end(); ++current) {
    if (precedes(*current, *selected)) selected = current;
  }
  return selected;
}

}
