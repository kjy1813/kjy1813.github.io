#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_greedy.hpp"
#include "mapping_solver_bridge_local_search.hpp"
#include "mapping_solver_bridge_cfgr_multi.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace zonalsdv::ee;
using zonalsdv::ee::solver_bridge::Mode, zonalsdv::ee::solver_bridge::Options;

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
  zonalsdv::ee::solver_bridge::write_source_provenance(std::cout);
  std::cout << "}\n";
  return result.status == SolverCandidateStatus::Feasible ? 0 : 1;
}

int print_oracle(const MappingSolverInput& input, const Options& options,
                 zonalsdv::ee::solver_bridge::BridgeTiming& timing) {
  const auto wall_time_ns = zonalsdv::ee::solver_bridge::begin_algorithm(
      timing, options.maximum_end_to_end_time_ms,
      std::numeric_limits<std::uint64_t>::max());
  FiniteRouteOracleResult result;
  if (timing.budget_exhausted_before_algorithm) {
    result.status = FiniteRouteOracleStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
  } else {
    result = finite_route_mapping_oracle(
        input, {options.maximum_assignments, options.maximum_routes,
                wall_time_ns});
    zonalsdv::ee::solver_bridge::finish_algorithm(timing);
  }
  std::cout << "{\"schema_version\":1,\"record_type\":\"finite_route_oracle\""
            << ",\"status\":\"" << oracle_name(result.status) << '"'
            << ",\"candidate_scope\":\"finite_endpoint_route_candidates\""
            << ",\"global_claim\":false,\"search_space_complete\":"
            << (result.search_space_complete ? "true" : "false")
            << ",\"assignment_combinations_evaluated\":"
            << result.assignment_combinations_evaluated
             << ",\"route_combinations_evaluated\":"
             << result.route_combinations_evaluated
             << ",\"wall_elapsed_ns\":" << result.wall_elapsed_ns
             << ",\"wall_time_limit_reached\":"
             << (result.wall_time_limit_reached ? "true" : "false")
             << ",\"limits\":{\"maximum_assignments\":"
            << options.maximum_assignments << ",\"maximum_routes\":"
            << options.maximum_routes << "},";
  print_objective(result.objective);
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  zonalsdv::ee::solver_bridge::write_source_provenance(std::cout);
  zonalsdv::ee::solver_bridge::write_timing(
      timing, options.maximum_end_to_end_time_ms, std::cout);
  std::cout << "}\n";
  return result.status == FiniteRouteOracleStatus::OptimalWithinCandidates ? 0
                                                                           : 1;
}

int print_model(const MappingSolverInput& input, const Options& options) {
  std::ostringstream output;
  const auto validation = write_mapping_solver_json(input, output);
  auto text = output.str();
  text.resize(text.size() - 2);
  std::cout << text;
  zonalsdv::ee::solver_bridge::write_fixture_context(options, input, std::cout);
  zonalsdv::ee::solver_bridge::write_source_provenance(std::cout);
  std::cout << "}\n";
  return validation.status == MappingSolverInputStatus::Ready ? 0 : 1;
}

}

int main(const int argc, char** argv) {
  zonalsdv::ee::solver_bridge::BridgeTiming timing{
      zonalsdv::ee::solver_bridge::BridgeClock::now()};
  try {
    const auto options =
        zonalsdv::ee::solver_bridge::parse_options(argc, argv);
    timing.options_parsed = zonalsdv::ee::solver_bridge::BridgeClock::now();
    const auto input = zonalsdv::ee::solver_bridge::make_input(options);
    timing.model_ready = zonalsdv::ee::solver_bridge::BridgeClock::now();
    switch (options.mode) {
      case Mode::EmitModel:
        return print_model(input, options);
      case Mode::ValidateCandidate:
        return print_candidate(input, options);
      case Mode::Oracle:
        return print_oracle(input, options, timing);
      case Mode::LocalSearch:
        return zonalsdv::ee::solver_bridge::print_local_search(input, options,
                                                               timing);
      case Mode::Greedy:
        return zonalsdv::ee::solver_bridge::print_greedy(input, options,
                                                         timing);
      case Mode::CfgrMulti:
        return zonalsdv::ee::solver_bridge::print_cfgr_multi(input, options,
                                                              timing);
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
