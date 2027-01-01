#pragma once

#include "ee/mapping_solver.hpp"

#include <cstdint>
#include <optional>

namespace zonalsdv::ee::detail {

class IncrementalObjectiveState;
class CfgrCpuDependencyState;

class ValidatedSolverInputSnapshot {
 public:
  explicit ValidatedSolverInputSnapshot(const MappingSolverInput& input);
  const MappingSolverInput& input() const { return input_; }
  const MappingSolverInputValidation& validation() const { return validation_; }
  SolverCandidateResult candidate(const std::vector<std::size_t>& assignments,
                                  const std::vector<std::size_t>& routes,
                                  IncrementalObjectiveState* objective_state,
                                  std::uint64_t* validation_calls = nullptr,
                                  bool reuse_input_validation = true,
                                  bool partial_validation = false,
                                  std::uint64_t* partial_calls = nullptr,
                                  std::uint64_t* final_verification_calls = nullptr) const;
  SolverCandidateResult candidate_with_cpu_dependency(
      const std::vector<std::size_t>& assignments,
      const std::vector<std::size_t>& routes, IncrementalObjectiveState* objective_state,
      const CfgrCpuDependencyState* state, bool reuse_input_validation,
      std::uint64_t& validation_calls, std::uint64_t& dependency_calls,
      std::uint64_t& final_verification_calls) const;

 private:
  const MappingSolverInput input_;
  const MappingSolverInputValidation validation_;
};

[[nodiscard]] SolverCandidateResult mapping_from_solver_indices_counted(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes, IncrementalObjectiveState* objective_state,
    std::uint64_t& validation_calls);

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
