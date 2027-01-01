#pragma once

#include "mapping_solver_fixture.hpp"

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee::solver_bridge {

enum class Mode {
  EmitModel,
  ValidateCandidate,
  Oracle,
  LocalSearch,
  Greedy,
  CfgrMulti,
};

struct Options {
  std::string fixture;
  SolverObjectiveKind objective;
  Mode mode;
  std::vector<std::size_t> assignment_nodes;
  std::vector<std::size_t> route_candidates;
  std::uint64_t maximum_assignments{1'000'000};
  std::uint64_t maximum_routes{1'000'000};
  std::uint64_t maximum_candidate_evaluations{1'000'000};
  std::uint64_t maximum_local_search_iterations{1'000};
  std::uint64_t maximum_wall_time_ms{30'000};
  std::optional<std::uint64_t> maximum_end_to_end_time_ms;
  std::uint64_t maximum_path_exploration_steps{1'000'000};
  std::uint64_t maximum_three_function_move_combinations{};
  std::uint64_t maximum_four_function_move_combinations{};
  std::uint64_t maximum_cfgr_function_groups{1'000'000};
  std::uint64_t maximum_cfgr_assignment_candidates{1'000'000};
  std::uint64_t maximum_cfgr_route_candidate_evaluations{1'000'000};
  std::size_t maximum_cfgr_group_size{3};
  CfgrConflictGuidance cfgr_conflict_guidance{
      CfgrConflictGuidance::ValidationAndStructural};
  bool cfgr_incremental_objective_enabled{true};
  bool cfgr_input_validation_reuse_enabled{};
  bool cfgr_adaptive_partial_validation_enabled{};
  bool cfgr_dependency_partial_validation_enabled{};
  bool cfgr_ace_enabled{};
  bool cfgr_ace_adaptive{};
  bool cfgr_ace_no_fusion{};
  bool cfgr_ace_cpu{};
  bool cfgr_ace_memory{};
  bool cfgr_ace_affinity{};
  bool cfgr_ace_relations{};
  bool cfgr_ace_deadline{};
  std::size_t cfgr_candidate_cache_capacity{};
  bool profile_local_search{};
  bool incremental_objective_enabled{};
  bool deterministic_multi_start{};
  bool balanced_deterministic_multi_start{};
  bool adaptive_balanced_deterministic_multi_start{};
  std::vector<std::size_t> search_start_nodes;
  std::optional<solver_fixture::SizeControlledFixtureConfig> size_controlled;
  std::optional<solver_fixture::DiversifiedFixtureConfig> diversified;
};

void usage(std::ostream& output);

[[nodiscard]] Options parse_options(int argc, char** argv);

[[nodiscard]] MappingSolverInput make_input(const Options& options);

void write_fixture_context(const Options& options,
                           const MappingSolverInput& input,
                           std::ostream& output);

void write_source_provenance(std::ostream& output);

}
