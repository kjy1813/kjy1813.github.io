#pragma once

#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_timing.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace zonalsdv::ee::solver_bridge {

enum class GreedyProjectionStatus {
  NotAttempted,
  Exact,
  AssignmentUnavailable,
  AssignmentAmbiguous,
  RouteUnavailable,
  RouteAmbiguous,
};

struct GreedyBridgeResult {
  MappingCandidateStatus greedy_status{MappingCandidateStatus::InvalidProblem};
  GreedyProjectionStatus projection_status{
      GreedyProjectionStatus::NotAttempted};
  std::optional<SolverCandidateResult> candidate;
  std::vector<std::size_t> assignment_node_indices;
  std::vector<std::size_t> route_candidate_indices;
  std::uint64_t path_exploration_steps{};
  bool path_exploration_limit_reached{};
};

[[nodiscard]] GreedyBridgeResult run_greedy_bridge(
    const MappingSolverInput& input, std::uint64_t maximum_path_steps);

int print_greedy(const MappingSolverInput& input, const Options& options,
                 BridgeTiming& timing);

}
