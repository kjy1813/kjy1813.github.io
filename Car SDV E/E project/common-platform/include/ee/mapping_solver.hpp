#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee {

inline constexpr std::uint64_t solver_maximum_exact_integer =
    9'007'199'254'740'992ULL;

enum class SolverObjectiveKind {
  NominalWeightedMean,
  RobustWorst,
};

struct ScenarioObjectiveWeight {
  std::string scenario_id;
  std::uint64_t weight;
};

struct SolverObjectiveConfig {
  SolverObjectiveKind kind;
  std::vector<ScenarioObjectiveWeight> scenario_weights;
  std::uint64_t cpu_weight;
  std::uint64_t traffic_weight;
  std::uint64_t cpu_scale_ppm;
  std::uint64_t traffic_scale_bytes_per_second;
};

struct EndpointRouteCandidate {
  std::size_t source_node_index;
  std::size_t destination_node_index;
  std::vector<std::string> link_ids;
};

struct EdgeRouteCandidateSet {
  std::string edge_id;
  std::vector<EndpointRouteCandidate> candidates;
};

struct MappingSolverInput {
  MappingProblem problem;
  std::vector<EdgeRouteCandidateSet> route_candidates;
  SolverObjectiveConfig objective;
};

enum class MappingSolverInputStatus {
  Ready,
  InvalidProblem,
  InvalidConfiguration,
  UnsupportedNumericRange,
};

struct MappingSolverInputValidation {
  MappingSolverInputStatus status{MappingSolverInputStatus::InvalidConfiguration};
  std::string detail;
};

struct MappingSolverObjectiveValue {
  std::uint64_t numerator{};
  std::uint64_t denominator{};
  std::vector<std::uint64_t> scenario_peak_cpu_ppm;
  std::vector<std::uint64_t> scenario_routed_traffic_bytes_per_second;
};

enum class SolverCandidateStatus {
  Feasible,
  Infeasible,
  InvalidIndices,
  InvalidInput,
  UnsupportedNumericRange,
};

struct SolverCandidateResult {
  SolverCandidateStatus status{SolverCandidateStatus::InvalidInput};
  std::optional<FunctionMapping> mapping;
  std::optional<MappingValidationReport> validation;
  std::optional<MappingSolverObjectiveValue> objective;
};

struct FiniteRouteOracleLimits {
  std::uint64_t maximum_assignment_combinations;
  std::uint64_t maximum_route_combinations;
};

enum class FiniteRouteOracleStatus {
  OptimalWithinCandidates,
  NoFeasibleWithinCandidates,
  SearchLimitReached,
  InvalidInput,
  UnsupportedNumericRange,
};

struct FiniteRouteOracleResult {
  FiniteRouteOracleStatus status{FiniteRouteOracleStatus::InvalidInput};
  std::optional<FunctionMapping> mapping;
  std::optional<MappingSolverObjectiveValue> objective;
  std::uint64_t assignment_combinations_evaluated{};
  std::uint64_t route_combinations_evaluated{};
  bool search_space_complete{};
};

[[nodiscard]] MappingSolverInputValidation validate_mapping_solver_input(
    const MappingSolverInput& input);

[[nodiscard]] SolverCandidateResult mapping_from_solver_indices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices);

[[nodiscard]] FiniteRouteOracleResult finite_route_mapping_oracle(
    const MappingSolverInput& input, FiniteRouteOracleLimits limits);

[[nodiscard]] MappingSolverInputValidation write_mapping_solver_json(
    const MappingSolverInput& input, std::ostream& output);

}
