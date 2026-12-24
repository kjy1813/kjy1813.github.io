#include "runtime_release_plan.hpp"

#include <algorithm>
#include <limits>

namespace zonalsdv::sdv::baseline {
namespace {

constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;

}

std::optional<std::uint64_t> make_timeline_anchor(
    const std::uint64_t readiness_ns) {
  if (readiness_ns == 0 ||
      readiness_ns > std::numeric_limits<std::uint64_t>::max() -
                         scheduled_setup_guard_ns) {
    return std::nullopt;
  }
  return readiness_ns + scheduled_setup_guard_ns;
}

bool setup_completed_before_timeline(
    const std::uint64_t setup_completed_ns,
    const std::uint64_t timeline_anchor_ns) noexcept {
  return setup_completed_ns != 0 && setup_completed_ns <= timeline_anchor_ns;
}

std::optional<std::vector<PlannedRelease>> make_release_plan(
    const Options& options, const std::string& run_id,
    const std::uint64_t origin_ns) {
  std::vector<PlannedRelease> plan;
  plan.reserve(static_cast<std::size_t>(options.jobs));
  for (std::size_t task_order = 0; task_order < options.tasks.size(); ++task_order) {
    const auto& task = options.tasks[task_order];
    for (std::uint64_t sequence = 0; sequence < task.jobs; ++sequence) {
      const auto group = sequence / task.burst_size;
      if (group > maximum_run_duration_ns / task.period_ns) return std::nullopt;
      const auto offset = group * task.period_ns;
      if (task.phase_ns > maximum_run_duration_ns - offset ||
          origin_ns > std::numeric_limits<std::uint64_t>::max() -
                          task.phase_ns - offset) {
        return std::nullopt;
      }
      const auto release_ns = origin_ns + task.phase_ns + offset;
      if (release_ns > std::numeric_limits<std::uint64_t>::max() -
                           task.relative_deadline_ns) {
        return std::nullopt;
      }
      plan.push_back(PlannedRelease{
          zonalsdv::common::JobRelease{
              {task.task_id, sequence, run_id}, release_ns,
              release_ns + task.relative_deadline_ns, std::nullopt},
          task.priority, task.work_iterations, task.estimated_cost_ns,
          task_order});
    }
  }
  std::stable_sort(plan.begin(), plan.end(), [](const PlannedRelease& left,
                                                const PlannedRelease& right) {
    if (left.release.release_ns != right.release.release_ns) {
      return left.release.release_ns < right.release.release_ns;
    }
    if (left.task_order != right.task_order) return left.task_order < right.task_order;
    return left.release.id.sequence < right.release.id.sequence;
  });
  return plan;
}

}
