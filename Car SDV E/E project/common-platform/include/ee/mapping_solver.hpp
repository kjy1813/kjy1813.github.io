#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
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
  std::uint64_t maximum_wall_time_ns{
      std::numeric_limits<std::uint64_t>::max()};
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
  std::uint64_t wall_elapsed_ns{};
  bool wall_time_limit_reached{};
  bool search_space_complete{};
};

struct ScenarioAwareSearchLimits {
  std::uint64_t maximum_candidate_evaluations;
  std::uint64_t maximum_local_search_iterations;
  std::uint64_t maximum_wall_time_ns;
  bool profiling_enabled{};
  std::uint64_t maximum_three_function_move_combinations{};
  bool incremental_objective_enabled{};
  std::uint64_t maximum_four_function_move_combinations{};
};

struct ScenarioAwareSearchStart {
  std::vector<std::size_t> assignment_node_indices;
};

enum class ScenarioAwareMultiStartAllocation {
  GreedyShare,
  Balanced,
  AdaptiveBalanced,
};

struct ScenarioAwareMultiStartConfig {
  std::vector<ScenarioAwareSearchStart> additional_starts;
  ScenarioAwareMultiStartAllocation allocation{
      ScenarioAwareMultiStartAllocation::GreedyShare};
};

enum class ScenarioAwareSearchStatus {
  CandidateFound,
  HeuristicNoFeasibleCandidate,
  HeuristicNoRouteCandidate,
  SearchLimitReached,
  WallTimeLimitReached,
  InvalidInput,
  UnsupportedNumericRange,
};

struct ScenarioAwareStartProfile {
  std::size_t start_index{};
  bool timing_attribution_known{true};
  std::uint64_t elapsed_ns{};
  std::uint64_t first_quota_elapsed_ns{};
  std::uint64_t redistribution_elapsed_ns{};
  std::uint64_t initialization_elapsed_ns{};
  std::uint64_t improvement_elapsed_ns{};
  std::uint64_t move_elapsed_ns{};
  std::uint64_t swap_elapsed_ns{};
  std::uint64_t three_function_move_elapsed_ns{};
  std::uint64_t four_function_move_elapsed_ns{};
  std::uint64_t candidate_evaluations{};
  std::uint64_t local_search_iterations{};
  std::uint64_t three_function_move_combinations_examined{};
  std::uint64_t four_function_move_combinations_examined{};
  std::uint64_t initialization_candidate_evaluations{};
  std::uint64_t move_candidate_evaluations{};
  std::uint64_t swap_candidate_evaluations{};
  std::uint64_t three_function_move_candidate_evaluations{};
  std::uint64_t four_function_move_candidate_evaluations{};
  std::uint64_t improving_moves{};
  std::uint64_t improving_swaps{};
  std::uint64_t improving_three_function_moves{};
  std::uint64_t improving_four_function_moves{};
  ScenarioAwareSearchStatus termination{
      ScenarioAwareSearchStatus::InvalidInput};
  bool initialization_completed{};
  bool locally_optimal{};
  std::optional<MappingSolverObjectiveValue> initial_objective;
  std::optional<MappingSolverObjectiveValue> objective;
};

struct ScenarioAwareSearchProfile {
  std::uint64_t initial_objective_numerator{};
  std::uint64_t initial_objective_denominator{};
  std::uint64_t objective_improvement_numerator{};
  std::uint64_t initialization_candidate_evaluations{};
  std::uint64_t move_neighbors_examined{};
  std::uint64_t move_assignments_considered{};
  std::uint64_t move_candidate_evaluations{};
  std::uint64_t swap_pairs_examined{};
  std::uint64_t swap_assignments_considered{};
  std::uint64_t swap_candidate_evaluations{};
  std::uint64_t three_function_move_combinations_examined{};
  std::uint64_t three_function_move_candidate_evaluations{};
  std::uint64_t four_function_move_combinations_examined{};
  std::uint64_t four_function_move_candidate_evaluations{};
  std::uint64_t validator_calls{};
  std::uint64_t validator_elapsed_ns{};
  std::uint64_t objective_calls{};
  std::uint64_t objective_elapsed_ns{};
  std::uint64_t candidate_evaluation_elapsed_ns{};
  std::uint64_t incremental_objective_initializations{};
  std::uint64_t incremental_objective_initialization_elapsed_ns{};
  std::uint64_t initialization_elapsed_ns{};
  std::uint64_t improvement_elapsed_ns{};
  std::uint64_t move_elapsed_ns{};
  std::uint64_t swap_elapsed_ns{};
  std::uint64_t three_function_move_elapsed_ns{};
  std::uint64_t four_function_move_elapsed_ns{};
  std::uint64_t first_quota_elapsed_ns{};
  std::uint64_t redistribution_elapsed_ns{};
  std::vector<ScenarioAwareStartProfile> start_profiles;
};

struct ScenarioAwareStartTelemetry {
  std::size_t start_index{};
  std::uint64_t candidate_evaluation_quota{};
  std::uint64_t local_search_iteration_quota{};
  std::uint64_t first_quota_candidate_evaluations{};
  std::uint64_t first_quota_local_search_iterations{};
  ScenarioAwareSearchStatus first_quota_termination{
      ScenarioAwareSearchStatus::InvalidInput};
  std::uint64_t redistributed_candidate_evaluation_quota{};
  std::uint64_t redistributed_local_search_iteration_quota{};
  std::uint64_t redistributed_candidate_evaluations{};
  std::uint64_t redistributed_local_search_iterations{};
  std::uint64_t reinitializations{};
  std::uint64_t candidate_evaluations{};
  std::uint64_t local_search_iterations{};
  std::uint64_t three_function_move_combinations_examined{};
  std::uint64_t four_function_move_combinations_examined{};
  ScenarioAwareSearchStatus termination{
      ScenarioAwareSearchStatus::InvalidInput};
  bool initialization_completed{};
  bool locally_optimal{};
  std::optional<MappingSolverObjectiveValue> initial_objective;
  std::optional<MappingSolverObjectiveValue> objective;
};

struct ScenarioAwareSearchResult {
  ScenarioAwareSearchStatus status{ScenarioAwareSearchStatus::InvalidInput};
  std::optional<FunctionMapping> mapping;
  std::optional<MappingValidationReport> validation;
  std::optional<MappingSolverObjectiveValue> objective;
  std::vector<std::size_t> assignment_node_indices;
  std::vector<std::size_t> route_candidate_indices;
  std::uint64_t candidate_evaluations{};
  std::uint64_t local_search_iterations{};
  std::uint64_t three_function_move_combinations_examined{};
  std::uint64_t four_function_move_combinations_examined{};
  std::uint64_t improving_moves{};
  std::uint64_t improving_swaps{};
  std::uint64_t improving_three_function_moves{};
  std::uint64_t improving_four_function_moves{};
  std::uint64_t infeasible_candidates{};
  std::uint64_t assignments_without_route_candidates{};
  std::uint64_t wall_elapsed_ns{};
  bool locally_optimal{};
  bool wall_time_limit_reached{};
  std::uint64_t starts_attempted{};
  std::uint64_t starts_completed{};
  std::optional<std::size_t> winning_start_index;
  std::vector<ScenarioAwareStartTelemetry> start_telemetry;
  std::optional<ScenarioAwareSearchProfile> profile;
};

struct CfgrSearchLimits {
  std::uint64_t maximum_neighbors;
  std::uint64_t maximum_route_candidate_evaluations;
};

enum class CfgrSearchStatus {
  CandidateFound,
  NoFeasibleCandidate,
  NoRouteCandidate,
  SearchLimitReached,
  InvalidInput,
  UnsupportedNumericRange,
  FinalValidationFailed,
};

struct CfgrSearchResult {
  CfgrSearchStatus status{CfgrSearchStatus::InvalidInput};
  std::optional<SolverCandidateResult> candidate;
  std::vector<std::size_t> function_order;
  std::vector<std::vector<std::size_t>> node_orders;
  std::uint64_t neighbors_examined{};
  std::uint64_t route_candidate_evaluations{};
  std::uint64_t infeasible_candidates{};
  std::uint64_t assignments_without_route_candidates{};
};

enum class CfgrConflictKind {
  ValidationIssue,
  SharedNodeResource,
  RouteCoupling,
};

enum class CfgrConflictGuidance {
  ValidationOnly,
  StructuralOnly,
  ValidationAndStructural,
  Disabled,
};

struct CfgrConflictEdge {
  std::size_t first_function_index{};
  std::size_t second_function_index{};
  CfgrConflictKind kind{CfgrConflictKind::ValidationIssue};
  std::optional<MappingIssueCode> issue_code;
  std::string resource_id;
};

struct CfgrMultiSearchLimits {
  std::uint64_t maximum_function_groups{};
  std::uint64_t maximum_assignment_candidates{};
  std::uint64_t maximum_route_candidate_evaluations{};
  std::size_t maximum_group_size{3};
  std::uint64_t maximum_wall_time_ns{std::numeric_limits<std::uint64_t>::max()};
  std::function<std::uint64_t()> wall_clock_ns;
  CfgrConflictGuidance conflict_guidance{
      CfgrConflictGuidance::ValidationAndStructural};
  bool incremental_objective_enabled{true};
  bool input_validation_reuse_enabled{};
  std::size_t candidate_cache_capacity{};
  bool adaptive_partial_validation_enabled{};
  bool dependency_partial_validation_enabled{};
  std::function<std::uint64_t()> overall_clock_ns{};
  bool ace_validation_enabled{};
  bool ace_adaptive_enabled{};
  bool ace_fusion_enabled{true};
  bool ace_nonlink_cpu{};
  bool ace_nonlink_memory{};
  bool ace_nonlink_affinity{};
  bool ace_nonlink_relations{};
  bool ace_nonlink_deadline{};
  std::function<void(const SolverCandidateResult&)> candidate_observer{};
};

enum class CfgrCandidateAvailability {
  NoCandidate,
  VerifiedWithinLimit,
  VerifiedAfterLimit,
  FinalValidationFailed,
};

struct CfgrMultiSearchResult {
  CfgrSearchStatus status{CfgrSearchStatus::InvalidInput};
  std::optional<SolverCandidateResult> candidate;
  std::vector<std::size_t> assignment_node_indices;
  std::vector<std::size_t> route_candidate_indices;
  std::vector<CfgrConflictEdge> conflict_graph;
  std::vector<CfgrConflictEdge> structural_adjacency;
  // The function group selected by the final from-input pass; empty means
  // that pass found no improving group. The winning fields retain the best pass.
  std::vector<std::size_t> selected_function_group;
  std::optional<std::vector<CfgrConflictEdge>> winning_conflict_graph;
  std::optional<std::vector<CfgrConflictEdge>> winning_structural_adjacency;
  std::optional<std::vector<std::size_t>> winning_selected_function_group;
  std::uint64_t function_groups_examined{};
  std::uint64_t assignment_candidates_examined{};
  std::uint64_t route_candidate_evaluations{};
  std::uint64_t initialization_assignment_candidates{};
  std::uint64_t initialization_route_candidate_evaluations{};
  std::uint64_t initialization_elapsed_ns{};
  std::uint64_t infeasible_candidates{};
  std::uint64_t assignments_without_route_candidates{};
  std::uint64_t wall_elapsed_ns{};
  bool wall_time_limit_reached{};
  std::uint64_t solver_input_validation_calls{};
  std::uint64_t solver_input_validation_reuses{};
  std::uint64_t candidate_cache_hits{};
  std::uint64_t candidate_cache_misses{};
  std::uint64_t candidate_cache_evictions{};
  std::uint64_t candidate_mapping_validation_calls{};
  std::size_t candidate_cache_peak_entries{};
  std::uint64_t candidate_cache_lookups{};
  std::uint64_t candidate_cache_inserts{};
  std::size_t candidate_cache_peak_key_index_elements{};
  std::uint64_t candidate_cache_lookup_elapsed_ns{};
  std::uint64_t candidate_cache_insert_elapsed_ns{};
  std::uint64_t partial_validation_calls{};
  std::uint64_t partial_validation_fallbacks{};
  std::uint64_t partial_final_verification_calls{};
  std::uint64_t dependency_partial_validation_calls{};
  std::uint64_t dependency_partial_fallbacks{};
  std::uint64_t final_incumbent_validation_calls{};
  bool final_incumbent_validation_passed{};
  std::optional<MappingValidationReport> final_incumbent_validation_report;
  std::uint64_t final_validation_elapsed_ns{};
  std::uint64_t total_elapsed_ns{};
  bool total_time_limit_reached{};
  CfgrCandidateAvailability candidate_availability{CfgrCandidateAvailability::NoCandidate};
  std::uint64_t candidate_cache_create_calls{};
  std::uint64_t candidate_cache_create_elapsed_ns{};
  std::uint64_t candidate_cache_insert_only_elapsed_ns{};
  std::uint64_t candidate_cache_eviction_elapsed_ns{};
  std::uint64_t candidate_cache_destroy_calls{};
  std::uint64_t candidate_cache_destroy_elapsed_ns{};
  std::uint64_t candidate_cache_destroyed_entries{};
  std::uint64_t candidate_cache_peak_key_index_payload_bytes{};
  std::uint64_t pre_search_elapsed_ns{};
  std::uint64_t ace_initializations{};
  std::uint64_t ace_unavailable_passes{};
  std::uint64_t ace_incremental_calls{};
  std::uint64_t ace_full_fallback_calls{};
  std::uint64_t ace_selections{};
  std::uint64_t ace_rollbacks{};
  std::uint64_t ace_objective_delta_calls{};
  std::uint64_t ace_objective_full_calls{};
  std::uint64_t ace_objective_initializations{};
  std::uint64_t ace_objective_initialization_successes{};
  std::uint64_t ace_nonlink_incremental_calls{};
  std::uint64_t ace_nonlink_fallback_calls{};
  std::uint64_t ace_nonlink_fallback_invalid_model{};
  std::uint64_t ace_nonlink_fallback_route_bounds{};
  std::uint64_t ace_nonlink_fallback_nonlink_bounds{};
  std::uint64_t ace_nonlink_fallback_candidate_shape{};
  std::uint64_t ace_nonlink_fallback_no_state{};
  std::uint64_t ace_nonlink_fallback_policy{};
  std::uint64_t ace_nonlink_changed_functions{};
  std::uint64_t ace_nonlink_cpu_functions{};
  std::uint64_t ace_nonlink_memory_functions{};
  std::uint64_t ace_nonlink_affinity_functions{};
  std::uint64_t ace_nonlink_relation_groups{};
  std::uint64_t ace_nonlink_deadline_functions{};
};

[[nodiscard]] MappingSolverInputValidation validate_mapping_solver_input(
    const MappingSolverInput& input);

[[nodiscard]] SolverCandidateResult mapping_from_solver_indices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices);

[[nodiscard]] FiniteRouteOracleResult finite_route_mapping_oracle(
    const MappingSolverInput& input, FiniteRouteOracleLimits limits);

[[nodiscard]] ScenarioAwareSearchResult scenario_aware_local_search(
    const MappingSolverInput& input, ScenarioAwareSearchLimits limits,
    std::optional<ScenarioAwareSearchStart> start = std::nullopt);

[[nodiscard]] ScenarioAwareSearchResult scenario_aware_multi_start_search(
    const MappingSolverInput& input, ScenarioAwareSearchLimits limits,
    const ScenarioAwareMultiStartConfig& config);

[[nodiscard]] CfgrSearchResult cfgr_conflict_guided_reallocation(
    const MappingSolverInput& input,
    const ScenarioAwareSearchStart& seed,
    CfgrSearchLimits limits);

[[nodiscard]] CfgrMultiSearchResult
cfgr_conflict_graph_guided_multi_reallocation(
    const MappingSolverInput& input, const ScenarioAwareSearchStart& seed,
    CfgrMultiSearchLimits limits);

[[nodiscard]] CfgrMultiSearchResult
cfgr_conflict_graph_guided_multi_from_input(const MappingSolverInput& input,
                                            CfgrMultiSearchLimits limits);

[[nodiscard]] MappingSolverInputValidation write_mapping_solver_json(
    const MappingSolverInput& input, std::ostream& output);

}
