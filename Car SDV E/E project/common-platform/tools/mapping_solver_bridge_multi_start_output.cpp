#include "mapping_solver_bridge_multi_start_output.hpp"

#include <cstddef>
#include <iostream>

namespace zonalsdv::ee::solver_bridge {

const char* local_search_status_name(const ScenarioAwareSearchStatus status) {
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
              << ",\"first_quota_candidate_evaluations\":"
              << start.first_quota_candidate_evaluations
              << ",\"first_quota_local_search_iterations\":"
              << start.first_quota_local_search_iterations
              << ",\"first_quota_termination\":\""
              << local_search_status_name(start.first_quota_termination) << '"'
              << ",\"redistributed_candidate_evaluation_quota\":"
              << start.redistributed_candidate_evaluation_quota
              << ",\"redistributed_local_search_iteration_quota\":"
              << start.redistributed_local_search_iteration_quota
              << ",\"redistributed_candidate_evaluations\":"
              << start.redistributed_candidate_evaluations
              << ",\"redistributed_local_search_iterations\":"
              << start.redistributed_local_search_iterations
              << ",\"reinitializations\":" << start.reinitializations
              << ",\"candidate_evaluations\":" << start.candidate_evaluations
              << ",\"local_search_iterations\":"
              << start.local_search_iterations
              << ",\"three_function_move_combinations_examined\":"
              << start.three_function_move_combinations_examined
              << ",\"four_function_move_combinations_examined\":"
              << start.four_function_move_combinations_examined
              << ",\"termination\":\""
              << local_search_status_name(start.termination)
              << "\",\"initialization_completed\":"
              << (start.initialization_completed ? "true" : "false")
              << ",\"locally_optimal\":"
              << (start.locally_optimal ? "true" : "false")
              << ",\"initial_objective_numerator\":";
    if (start.initial_objective.has_value()) {
      std::cout << start.initial_objective->numerator
                << ",\"initial_objective_denominator\":"
                << start.initial_objective->denominator;
    } else {
      std::cout << "null,\"initial_objective_denominator\":null";
    }
    std::cout << ",\"objective_numerator\":";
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
