#pragma once

#include "ee/mapping_solver.hpp"

#include <cstdint>
#include <optional>

namespace zonalsdv::ee::detail {

class IncrementalObjectiveState;

[[nodiscard]] bool checked_add(std::uint64_t left, std::uint64_t right,
                               std::uint64_t& result) noexcept;

[[nodiscard]] bool checked_multiply(std::uint64_t left, std::uint64_t right,
                                     std::uint64_t& result) noexcept;

[[nodiscard]] MappingSolverInputValidation validate_solver_numeric_range(
    const MappingSolverInput& input);

[[nodiscard]] std::optional<MappingSolverObjectiveValue>
evaluate_solver_objective(const MappingSolverInput& input,
                           const FunctionMapping& mapping);

[[nodiscard]] std::optional<MappingSolverObjectiveValue>
evaluate_solver_objective_from_indices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices);

[[nodiscard]] SolverCandidateResult
mapping_from_solver_indices_incremental_profiled(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices,
    IncrementalObjectiveState& objective_state,
    ScenarioAwareSearchProfile* profile);

[[nodiscard]] std::optional<MappingSolverObjectiveValue>
compose_solver_objective(
    const MappingSolverInput& input,
    std::vector<std::uint64_t> scenario_peak_cpu_ppm,
    std::vector<std::uint64_t> scenario_routed_traffic_bytes_per_second);

[[nodiscard]] SolverCandidateResult mapping_from_solver_indices_profiled(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices,
    ScenarioAwareSearchProfile& profile);

}
