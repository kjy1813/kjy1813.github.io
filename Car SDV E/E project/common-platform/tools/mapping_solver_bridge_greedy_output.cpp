#include "mapping_solver_bridge_greedy.hpp"

#include <cstddef>
#include <iostream>
#include <limits>
#include <optional>
#include <vector>

namespace zonalsdv::ee::solver_bridge {
namespace {

const char* greedy_name(const MappingCandidateStatus status) {
  switch (status) {
    case MappingCandidateStatus::CandidateFound:
      return "candidate_found";
    case MappingCandidateStatus::InvalidProblem:
      return "invalid_problem";
    case MappingCandidateStatus::InvalidManualCandidate:
      return "invalid_manual_candidate";
    case MappingCandidateStatus::HeuristicNoCandidateFound:
      return "heuristic_no_candidate_found";
    case MappingCandidateStatus::SearchLimitReached:
      return "search_limit_reached";
    case MappingCandidateStatus::ExhaustiveNoFeasibleMapping:
      return "exhaustive_no_feasible_mapping";
  }
  return "invalid_problem";
}

const char* projection_name(const GreedyProjectionStatus status) {
  switch (status) {
    case GreedyProjectionStatus::NotAttempted:
      return "not_attempted";
    case GreedyProjectionStatus::Exact:
      return "exact";
    case GreedyProjectionStatus::AssignmentUnavailable:
      return "assignment_unavailable";
    case GreedyProjectionStatus::AssignmentAmbiguous:
      return "assignment_ambiguous";
    case GreedyProjectionStatus::RouteUnavailable:
      return "route_unavailable";
    case GreedyProjectionStatus::RouteAmbiguous:
      return "route_ambiguous";
  }
  return "not_attempted";
}

const char* candidate_name(const SolverCandidateStatus status) {
  switch (status) {
    case SolverCandidateStatus::Feasible:
      return "feasible";
    case SolverCandidateStatus::Infeasible:
      return "infeasible";
    case SolverCandidateStatus::InvalidIndices:
      return "invalid_indices";
    case SolverCandidateStatus::InvalidInput:
      return "invalid_input";
    case SolverCandidateStatus::UnsupportedNumericRange:
      return "unsupported_numeric_range";
  }
  return "invalid_input";
}

const char* validation_name(const MappingValidationStatus status) {
  switch (status) {
    case MappingValidationStatus::InvalidModel:
      return "invalid_model";
    case MappingValidationStatus::InvalidMapping:
      return "invalid_mapping";
    case MappingValidationStatus::InfeasibleMapping:
      return "infeasible_mapping";
    case MappingValidationStatus::Feasible:
      return "feasible";
  }
  return "invalid_mapping";
}

void print_indices(const char* name, const std::vector<std::size_t>& values) {
  std::cout << ",\"" << name << "\":[";
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << values[index];
  }
  std::cout << ']';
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

}

int print_greedy(const MappingSolverInput& input, const Options& options,
                  BridgeTiming& timing) {
  timing.budget_enforcement = BudgetEnforcement::CooperativePreAlgorithmOnly;
  static_cast<void>(begin_algorithm(
      timing, options.maximum_end_to_end_time_ms,
      std::numeric_limits<std::uint64_t>::max()));
  GreedyBridgeResult result;
  if (timing.budget_exhausted_before_algorithm) {
    result.greedy_status = MappingCandidateStatus::SearchLimitReached;
  } else {
    result = run_greedy_bridge(input, options.maximum_path_exploration_steps);
    finish_algorithm(timing);
  }
  std::cout << "{\"schema_version\":1,\"record_type\":\"greedy\""
            << ",\"status\":\"" << greedy_name(result.greedy_status) << '"'
            << ",\"projection_status\":\""
            << projection_name(result.projection_status) << '"'
            << ",\"candidate_scope\":\"finite_endpoint_route_candidates\""
            << ",\"global_claim\":false"
            << ",\"candidate_status\":";
  if (result.candidate.has_value()) {
    std::cout << '"' << candidate_name(result.candidate->status) << '"';
  } else {
    std::cout << "null";
  }
  std::cout << ",\"validation_status\":";
  if (result.candidate.has_value() && result.candidate->validation.has_value()) {
    std::cout << '"' << validation_name(result.candidate->validation->status)
              << '"';
  } else {
    std::cout << "null";
  }
  std::cout << ",\"path_exploration_steps\":"
            << result.path_exploration_steps
            << ",\"path_exploration_limit_reached\":"
            << (result.path_exploration_limit_reached ? "true" : "false")
            << ",\"limits\":{\"maximum_path_exploration_steps\":"
            << options.maximum_path_exploration_steps << "},";
  print_objective(result.candidate.has_value() ? result.candidate->objective
                                               : std::nullopt);
  print_indices("assignment_node_indices", result.assignment_node_indices);
  print_indices("route_candidate_indices", result.route_candidate_indices);
  write_fixture_context(options, input, std::cout);
  write_source_provenance(std::cout);
  write_timing(timing, options.maximum_end_to_end_time_ms, std::cout);
  std::cout << "}\n";
  return result.candidate.has_value() &&
                 result.candidate->status == SolverCandidateStatus::Feasible
             ? 0
             : 1;
}

}
