#include "mapping_solver_bridge_options.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace zonalsdv::ee;
using zonalsdv::ee::solver_bridge::Mode;
using zonalsdv::ee::solver_bridge::Options;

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

const char* oracle_name(const FiniteRouteOracleStatus status) {
  switch (status) {
    case FiniteRouteOracleStatus::OptimalWithinCandidates:
      return "optimal_within_candidates";
    case FiniteRouteOracleStatus::NoFeasibleWithinCandidates:
      return "no_feasible_within_candidates";
    case FiniteRouteOracleStatus::SearchLimitReached:
      return "search_limit_reached";
    case FiniteRouteOracleStatus::InvalidInput:
      return "invalid_input";
    case FiniteRouteOracleStatus::UnsupportedNumericRange:
      return "unsupported_numeric_range";
  }
  return "invalid_input";
}

const char* local_search_name(const ScenarioAwareSearchStatus status) {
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

int print_candidate(const MappingSolverInput& input, const Options& options) {
  const auto result = mapping_from_solver_indices(
      input, options.assignment_nodes, options.route_candidates);
  std::cout << "{\"schema_version\":1,\"record_type\":\"candidate_validation\""
            << ",\"candidate_status\":\"" << candidate_name(result.status)
            << "\",\"validation_status\":";
  if (result.validation.has_value()) {
    std::cout << '"' << validation_name(result.validation->status) << '"';
  } else {
    std::cout << "null";
  }
  std::cout << ',';
  print_objective(result.objective);
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  std::cout << "}\n";
  return result.status == SolverCandidateStatus::Feasible ? 0 : 1;
}

int print_oracle(const MappingSolverInput& input, const Options& options) {
  const auto result = finite_route_mapping_oracle(
      input, {options.maximum_assignments, options.maximum_routes});
  std::cout << "{\"schema_version\":1,\"record_type\":\"finite_route_oracle\""
            << ",\"status\":\"" << oracle_name(result.status) << '"'
            << ",\"candidate_scope\":\"finite_endpoint_route_candidates\""
            << ",\"global_claim\":false,\"search_space_complete\":"
            << (result.search_space_complete ? "true" : "false")
            << ",\"assignment_combinations_evaluated\":"
            << result.assignment_combinations_evaluated
            << ",\"route_combinations_evaluated\":"
            << result.route_combinations_evaluated
            << ",\"limits\":{\"maximum_assignments\":"
            << options.maximum_assignments << ",\"maximum_routes\":"
            << options.maximum_routes << "},";
  print_objective(result.objective);
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  std::cout << "}\n";
  return result.status == FiniteRouteOracleStatus::OptimalWithinCandidates ? 0
                                                                           : 1;
}

void print_indices(const char* name, const std::vector<std::size_t>& values) {
  std::cout << ",\"" << name << "\":[";
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << values[index];
  }
  std::cout << ']';
}

int print_local_search(const MappingSolverInput& input, const Options& options) {
  const auto result = scenario_aware_local_search(
      input, {options.maximum_candidate_evaluations,
              options.maximum_local_search_iterations,
              options.maximum_wall_time_ms * 1'000'000});
  std::cout << "{\"schema_version\":1,\"record_type\":\"local_search\""
            << ",\"status\":\"" << local_search_name(result.status) << '"'
            << ",\"candidate_scope\":\"finite_endpoint_route_candidates\""
            << ",\"global_claim\":false,\"locally_optimal\":"
            << (result.locally_optimal ? "true" : "false")
            << ",\"candidate_evaluations\":"
            << result.candidate_evaluations
            << ",\"local_search_iterations\":"
            << result.local_search_iterations << ",\"improving_moves\":"
            << result.improving_moves << ",\"improving_swaps\":"
            << result.improving_swaps << ",\"infeasible_candidates\":"
            << result.infeasible_candidates
            << ",\"assignments_without_route_candidates\":"
            << result.assignments_without_route_candidates
            << ",\"wall_elapsed_ns\":" << result.wall_elapsed_ns
            << ",\"wall_time_limit_reached\":"
            << (result.wall_time_limit_reached ? "true" : "false")
            << ",\"limits\":{\"maximum_candidate_evaluations\":"
            << options.maximum_candidate_evaluations
            << ",\"maximum_local_search_iterations\":"
            << options.maximum_local_search_iterations
            << ",\"maximum_wall_time_ms\":"
            << options.maximum_wall_time_ms << "},";
  print_objective(result.objective);
  print_indices("assignment_node_indices", result.assignment_node_indices);
  print_indices("route_candidate_indices", result.route_candidate_indices);
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  std::cout << "}\n";
  return result.status == ScenarioAwareSearchStatus::CandidateFound ? 0 : 1;
}

int print_model(const MappingSolverInput& input, const Options& options) {
  std::ostringstream output;
  const auto validation = write_mapping_solver_json(input, output);
  auto text = output.str();
  if (validation.status != MappingSolverInputStatus::Ready ||
      !options.size_controlled.has_value()) {
    std::cout << text;
    return validation.status == MappingSolverInputStatus::Ready ? 0 : 1;
  }
  text.resize(text.size() - 2);
  std::cout << text;
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  std::cout << "}\n";
  return 0;
}

}

int main(const int argc, char** argv) {
  try {
    const auto options =
        zonalsdv::ee::solver_bridge::parse_options(argc, argv);
    const auto input = zonalsdv::ee::solver_bridge::make_input(options);
    switch (options.mode) {
      case Mode::EmitModel:
        return print_model(input, options);
      case Mode::ValidateCandidate:
        return print_candidate(input, options);
      case Mode::Oracle:
        return print_oracle(input, options);
      case Mode::LocalSearch:
        return print_local_search(input, options);
    }
  } catch (const std::invalid_argument& error) {
    if (std::string_view{error.what()}.empty()) return 0;
    std::cerr << "mapping_solver_bridge: " << error.what() << '\n';
    zonalsdv::ee::solver_bridge::usage(std::cerr);
    return 2;
  } catch (const std::out_of_range&) {
    std::cerr << "mapping_solver_bridge: integer is out of range\n";
    return 2;
  }
  return 2;
}
