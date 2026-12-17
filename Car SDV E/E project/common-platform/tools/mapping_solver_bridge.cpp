#include "mapping_solver_fixture.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace zonalsdv::ee;

enum class Mode { EmitModel, ValidateCandidate, Oracle };

struct Options {
  std::optional<std::string> fixture;
  std::optional<SolverObjectiveKind> objective;
  std::optional<Mode> mode;
  std::vector<std::size_t> assignment_nodes;
  std::vector<std::size_t> route_candidates;
  std::uint64_t maximum_assignments{1'000'000};
  std::uint64_t maximum_routes{1'000'000};
};

void usage(std::ostream& output) {
  output << "Usage: mapping_solver_bridge --fixture "
            "tradeoff|constraints|infeasible --objective nominal|robust "
            "(--emit-model | --oracle | --validate-candidate "
            "[--assignment-node INDEX ...] [--route-candidate INDEX ...]) "
            "[--max-assignments N] [--max-routes N]\n";
}

std::uint64_t parse_unsigned(const std::string& text) {
  std::size_t parsed = 0;
  const auto value = std::stoull(text, &parsed);
  if (parsed != text.size()) throw std::invalid_argument("invalid integer");
  return value;
}

SolverObjectiveKind parse_objective(const std::string_view value) {
  if (value == "nominal") return SolverObjectiveKind::NominalWeightedMean;
  if (value == "robust") return SolverObjectiveKind::RobustWorst;
  throw std::invalid_argument("unknown objective");
}

void set_mode(Options& options, const Mode mode) {
  if (options.mode.has_value()) {
    throw std::invalid_argument("exactly one mode is required");
  }
  options.mode = mode;
}

Options parse(const int argc, char** argv) {
  Options options;
  for (int index = 1; index < argc; ++index) {
    const std::string_view option{argv[index]};
    if (option == "--help") {
      usage(std::cout);
      throw std::invalid_argument("");
    }
    if (option == "--emit-model") {
      set_mode(options, Mode::EmitModel);
      continue;
    }
    if (option == "--validate-candidate") {
      set_mode(options, Mode::ValidateCandidate);
      continue;
    }
    if (option == "--oracle") {
      set_mode(options, Mode::Oracle);
      continue;
    }
    if (index + 1 == argc) {
      throw std::invalid_argument(std::string(option) + " requires a value");
    }
    const std::string value{argv[++index]};
    if (option == "--fixture") {
      options.fixture = value;
    } else if (option == "--objective") {
      options.objective = parse_objective(value);
    } else if (option == "--assignment-node") {
      options.assignment_nodes.push_back(
          static_cast<std::size_t>(parse_unsigned(value)));
    } else if (option == "--route-candidate") {
      options.route_candidates.push_back(
          static_cast<std::size_t>(parse_unsigned(value)));
    } else if (option == "--max-assignments") {
      options.maximum_assignments = parse_unsigned(value);
    } else if (option == "--max-routes") {
      options.maximum_routes = parse_unsigned(value);
    } else {
      throw std::invalid_argument("unknown option: " + std::string(option));
    }
  }
  if (!options.fixture.has_value() || !options.objective.has_value() ||
      !options.mode.has_value()) {
    throw std::invalid_argument("fixture, objective, and one mode are required");
  }
  return options;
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
            << result.route_combinations_evaluated << ',';
  print_objective(result.objective);
  std::cout << "}\n";
  return result.status == FiniteRouteOracleStatus::OptimalWithinCandidates ? 0
                                                                           : 1;
}

}

int main(const int argc, char** argv) {
  try {
    const auto options = parse(argc, argv);
    const auto input = zonalsdv::ee::solver_fixture::make_input(
        *options.fixture, *options.objective);
    switch (*options.mode) {
      case Mode::EmitModel:
        return write_mapping_solver_json(input, std::cout).status ==
                       MappingSolverInputStatus::Ready
                   ? 0
                   : 1;
      case Mode::ValidateCandidate:
        return print_candidate(input, options);
      case Mode::Oracle:
        return print_oracle(input, options);
    }
  } catch (const std::invalid_argument& error) {
    if (std::string_view{error.what()}.empty()) return 0;
    std::cerr << "mapping_solver_bridge: " << error.what() << '\n';
    usage(std::cerr);
    return 2;
  } catch (const std::out_of_range&) {
    std::cerr << "mapping_solver_bridge: integer is out of range\n";
    return 2;
  }
  return 2;
}
