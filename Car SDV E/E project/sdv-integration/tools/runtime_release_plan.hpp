#pragma once

#include "runtime_baseline_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::sdv::baseline {

struct PlannedRelease {
  zonalsdv::common::JobRelease release;
  std::int32_t priority;
  std::uint64_t work_iterations;
  std::uint64_t estimated_cost_ns;
  std::size_t task_order;
};

[[nodiscard]] std::optional<std::uint64_t> make_timeline_anchor(
    std::uint64_t readiness_ns);
[[nodiscard]] bool setup_completed_before_timeline(
    std::uint64_t setup_completed_ns, std::uint64_t timeline_anchor_ns) noexcept;

[[nodiscard]] std::optional<std::vector<PlannedRelease>> make_release_plan(
    const Options& options, const std::string& run_id,
    std::uint64_t origin_ns);

}
