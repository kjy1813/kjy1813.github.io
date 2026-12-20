#include "mapping_solver_bridge_local_search.hpp"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <optional>
#include <vector>
namespace zonalsdv::ee::solver_bridge {
namespace {
const char* status_name(const ScenarioAwareSearchStatus status) {
  switch (status) {
    case ScenarioAwareSearchStatus::CandidateFound:
      return "candidate_found";
    case ScenarioAwareSearchStatus::HeuristicNoFeasibleCandidate:
      return "heuristic_no_feasible_candidate";
    case ScenarioAwareSearchStatus::HeuristicNoRouteCandidate:
      return "heuristic_no_route_candidate";
    case ScenarioAwareSearchStatus::SearchLimitReached:
      return "search_limit_reached";
    case ScenarioAwareSearchStatus::WallTimeLimitReached:
      return "wall_time_limit_reached";
    case ScenarioAwareSearchStatus::InvalidInput:
      return "invalid_input";
    case ScenarioAwareSearchStatus::UnsupportedNumericRange:
      return "unsupported_numeric_range";
  }
  return "invalid_input";
}
void print_objective(const std::optional<MappingSolverObjectiveValue>& value) {
  if (!value.has_value()) {
    std::cout << "\"objective_numerator\":null,\"objective_denominator\":null";
    return;
  }
  std::cout << "\"objective_numerator\":" << value->numerator
            << ",\"objective_denominator\":" << value->denominator
            << ",\"scenario_peak_cpu_ppm\":[";
  for (std::size_t index = 0; index < value->scenario_peak_cpu_ppm.size();
       ++index) {
    if (index != 0) std::cout << ',';
    std::cout << value->scenario_peak_cpu_ppm[index];
  }
  std::cout << "],\"scenario_routed_traffic_bytes_per_second\":[";
  for (std::size_t index = 0;
       index < value->scenario_routed_traffic_bytes_per_second.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << value->scenario_routed_traffic_bytes_per_second[index];
  }
  std::cout << ']';
}
void print_indices(const char* name, const std::vector<std::size_t>& values) {
  std::cout << ",\"" << name << "\":[";
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << values[index];
  }
  std::cout << ']';
}
ScenarioAwareSearchStart deterministic_alternate(
    const MappingSolverInput& input) {
  ScenarioAwareSearchStart start;
  for (const auto& function : input.problem.functions) {
    const auto& node_id = function.allowed_nodes[function.allowed_nodes.size() > 1];
    const auto node = std::find_if(
        input.problem.nodes.begin(), input.problem.nodes.end(),
        [&node_id](const auto& candidate) { return candidate.id == node_id; });
    start.assignment_node_indices.push_back(static_cast<std::size_t>(
        std::distance(input.problem.nodes.begin(), node)));
  }
  return start;
}
ScenarioAwareSearchResult run_search(const MappingSolverInput& input,
                                     const Options& options,
                                     const std::uint64_t wall_time_ns) {
  const ScenarioAwareSearchLimits limits{
      options.maximum_candidate_evaluations,
      options.maximum_local_search_iterations,
      wall_time_ns,
      options.profile_local_search,
      options.maximum_three_function_move_combinations,
      options.incremental_objective_enabled};
  if (options.deterministic_multi_start ||
      options.balanced_deterministic_multi_start) {
    return scenario_aware_multi_start_search(
        input, limits,
        {{deterministic_alternate(input)},
         options.balanced_deterministic_multi_start
             ? ScenarioAwareMultiStartAllocation::Balanced
             : ScenarioAwareMultiStartAllocation::GreedyShare});
  }
  const auto start = options.search_start_nodes.empty()
                         ? std::optional<ScenarioAwareSearchStart>{}
                         : ScenarioAwareSearchStart{options.search_start_nodes};
  return scenario_aware_local_search(input, limits, start);
}

void print_profile(const ScenarioAwareSearchResult& result) {
  if (!result.profile.has_value()) return;
  const auto& profile = *result.profile;
  std::cout << ",\"profile\":{\"timing_clock\":\"steady_clock\""
            << ",\"timing_perturbs_profiled_run\":true"
            << ",\"candidate_timing_scope\":\"validator_plus_objective\""
         << ",\"objective_timing_includes_internal_validation\":false"
            << ",\"termination_reason\":\"" << status_name(result.status)
            << '"' << ",\"initial_objective_numerator\":"
            << profile.initial_objective_numerator
            << ",\"initial_objective_denominator\":"
            << profile.initial_objective_denominator
            << ",\"objective_improvement_numerator\":"
            << profile.objective_improvement_numerator
            << ",\"initialization_candidate_evaluations\":"
            << profile.initialization_candidate_evaluations
            << ",\"move_neighbors_examined\":"
            << profile.move_neighbors_examined
            << ",\"move_assignments_considered\":"
            << profile.move_assignments_considered
            << ",\"move_candidate_evaluations\":"
            << profile.move_candidate_evaluations
            << ",\"swap_pairs_examined\":" << profile.swap_pairs_examined
            << ",\"swap_assignments_considered\":"
            << profile.swap_assignments_considered
             << ",\"swap_candidate_evaluations\":"
             << profile.swap_candidate_evaluations
            << ",\"three_function_move_combinations_examined\":"
            << profile.three_function_move_combinations_examined
            << ",\"three_function_move_candidate_evaluations\":"
            << profile.three_function_move_candidate_evaluations
            << ",\"validator_calls\":" << profile.validator_calls
            << ",\"validator_elapsed_ns\":" << profile.validator_elapsed_ns
            << ",\"objective_calls\":" << profile.objective_calls
            << ",\"objective_elapsed_ns\":" << profile.objective_elapsed_ns
            << ",\"candidate_evaluation_elapsed_ns\":"
            << profile.candidate_evaluation_elapsed_ns
            << ",\"incremental_objective_initializations\":"
            << profile.incremental_objective_initializations
            << ",\"incremental_objective_initialization_elapsed_ns\":"
            << profile.incremental_objective_initialization_elapsed_ns << '}';
}

void print_start_telemetry(const ScenarioAwareSearchResult& result) {
  std::cout << ",\"starts\":[";
  for (std::size_t index = 0; index < result.start_telemetry.size(); ++index) {
    if (index != 0) std::cout << ',';
    const auto& start = result.start_telemetry[index];
    std::cout << "{\"start_index\":" << start.start_index
              << ",\"candidate_evaluation_quota\":"
              << start.candidate_evaluation_quota
              << ",\"local_search_iteration_quota\":"
              << start.local_search_iteration_quota
              << ",\"candidate_evaluations\":" << start.candidate_evaluations
              << ",\"local_search_iterations\":" << start.local_search_iterations
              << ",\"three_function_move_combinations_examined\":"
              << start.three_function_move_combinations_examined
              << ",\"termination\":\""
              << status_name(start.termination)
              << "\",\"initialization_completed\":"
              << (start.initialization_completed ? "true" : "false")
              << ",\"locally_optimal\":"
              << (start.locally_optimal ? "true" : "false")
              << ",\"objective_numerator\":";
    if (start.objective.has_value()) {
      std::cout << start.objective->numerator
                << ",\"objective_denominator\":"
                << start.objective->denominator;
    } else {
      std::cout << "null,\"objective_denominator\":null";
    }
    std::cout << '}';
  }
  std::cout << ']';
}

}

int print_local_search(const MappingSolverInput& input, const Options& options,
                       BridgeTiming& timing) {
  const auto wall_time_ns = begin_algorithm(
      timing, options.maximum_end_to_end_time_ms,
      options.maximum_wall_time_ms * 1'000'000);
  ScenarioAwareSearchResult result;
  if (timing.budget_exhausted_before_algorithm) {
    result.status = ScenarioAwareSearchStatus::WallTimeLimitReached;
    result.wall_time_limit_reached = true;
  } else {
    result = run_search(input, options, wall_time_ns);
    finish_algorithm(timing);
  }
  std::cout << "{\"schema_version\":1,\"record_type\":\"local_search\""
            << ",\"status\":\"" << status_name(result.status) << '"'
            << ",\"candidate_scope\":\"finite_endpoint_route_candidates\""
            << ",\"global_claim\":false,\"locally_optimal\":"
            << (result.locally_optimal ? "true" : "false")
            << ",\"candidate_evaluations\":" << result.candidate_evaluations
            << ",\"local_search_iterations\":"
            << result.local_search_iterations
            << ",\"three_function_move_combinations_examined\":"
            << result.three_function_move_combinations_examined
            << ",\"improving_moves\":" << result.improving_moves
            << ",\"improving_swaps\":"
            << result.improving_swaps
            << ",\"improving_three_function_moves\":"
            << result.improving_three_function_moves
            << ",\"infeasible_candidates\":"
            << result.infeasible_candidates
            << ",\"assignments_without_route_candidates\":"
            << result.assignments_without_route_candidates
            << ",\"wall_elapsed_ns\":" << result.wall_elapsed_ns
            << ",\"wall_time_limit_reached\":"
            << (result.wall_time_limit_reached ? "true" : "false");
  if (options.deterministic_multi_start ||
      options.balanced_deterministic_multi_start) {
    std::cout << ",\"search_policy\":\""
              << (options.balanced_deterministic_multi_start
                      ? "deterministic_two_start_balanced"
                      : "deterministic_two_start")
              << '"'
              << ",\"starts_attempted\":" << result.starts_attempted
              << ",\"starts_completed\":" << result.starts_completed
              << ",\"winning_start_index\":";
    if (result.winning_start_index.has_value()) {
      std::cout << *result.winning_start_index;
    } else {
      std::cout << "null";
    }
    if (options.balanced_deterministic_multi_start) {
      print_start_telemetry(result);
    }
  }
  print_profile(result);
  std::cout << ",\"limits\":{\"maximum_candidate_evaluations\":"
            << options.maximum_candidate_evaluations
            << ",\"maximum_local_search_iterations\":"
             << options.maximum_local_search_iterations
             << ",\"maximum_wall_time_ms\":"
            << options.maximum_wall_time_ms
            << ",\"maximum_three_function_move_combinations\":"
            << options.maximum_three_function_move_combinations
            << ",\"incremental_objective_enabled\":"
            << (options.incremental_objective_enabled ? "true" : "false")
            << "},";
  print_objective(result.objective);
  print_indices("assignment_node_indices", result.assignment_node_indices);
  print_indices("route_candidate_indices", result.route_candidate_indices);
  write_fixture_context(options, input, std::cout);
  write_source_provenance(std::cout);
  write_timing(timing, options.maximum_end_to_end_time_ms, std::cout);
  std::cout << "}\n";
  return result.status == ScenarioAwareSearchStatus::CandidateFound ? 0 : 1;
}

}
