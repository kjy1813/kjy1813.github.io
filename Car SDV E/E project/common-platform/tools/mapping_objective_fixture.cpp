#include "ee/mapping_objective_fixture.hpp"

#include <cstddef>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

namespace fixture = zonalsdv::ee::objective_fixture;

struct Options {
  std::optional<fixture::ObjectiveKind> objective;
  std::optional<std::string> candidate_x_node;
};

void usage(std::ostream& output) {
  output << "Usage: mapping_objective_fixture "
            "[--objective nominal|robust] [--candidate-x-node NODE]\n";
}

fixture::ObjectiveKind parse_objective(const std::string_view value) {
  if (value == "nominal") return fixture::ObjectiveKind::NominalMeanPeak;
  if (value == "robust") return fixture::ObjectiveKind::RobustWorstPeak;
  throw std::invalid_argument("--objective has an unknown value");
}

Options parse(const int argc, char** argv) {
  Options options;
  for (int index = 1; index < argc; ++index) {
    const std::string_view option{argv[index]};
    if (option == "--help") {
      usage(std::cout);
      throw std::invalid_argument("");
    }
    if (index + 1 == argc) {
      throw std::invalid_argument(std::string(option) + " requires a value");
    }
    const std::string value{argv[++index]};
    if (option == "--objective") {
      options.objective = parse_objective(value);
    } else if (option == "--candidate-x-node") {
      options.candidate_x_node = value;
    } else {
      throw std::invalid_argument(std::string("unknown option: ") +
                                  std::string(option));
    }
  }
  if (options.objective.has_value() && options.candidate_x_node.has_value()) {
    throw std::invalid_argument(
        "--objective and --candidate-x-node are separate modes");
  }
  return options;
}

const char* objective_name(const fixture::ObjectiveKind objective) {
  switch (objective) {
    case fixture::ObjectiveKind::NominalMeanPeak:
      return "nominal";
    case fixture::ObjectiveKind::RobustWorstPeak:
      return "robust";
  }
  return "unknown";
}

const char* validation_name(
    const zonalsdv::ee::MappingValidationStatus status) {
  switch (status) {
    case zonalsdv::ee::MappingValidationStatus::InvalidModel:
      return "invalid_model";
    case zonalsdv::ee::MappingValidationStatus::InvalidMapping:
      return "invalid_mapping";
    case zonalsdv::ee::MappingValidationStatus::InfeasibleMapping:
      return "infeasible_mapping";
    case zonalsdv::ee::MappingValidationStatus::Feasible:
      return "feasible";
  }
  return "unknown";
}

const char* enumeration_name(const fixture::EnumerationStatus status) {
  switch (status) {
    case fixture::EnumerationStatus::Optimal:
      return "optimal";
    case fixture::EnumerationStatus::InvalidFixture:
      return "invalid_fixture";
    case fixture::EnumerationStatus::NoFeasibleMapping:
      return "no_feasible_mapping";
  }
  return "unknown";
}

std::string x_node(const zonalsdv::ee::FunctionMapping& mapping) {
  for (const auto& assignment : mapping.assignments) {
    if (assignment.function_id == "X") return assignment.node_id;
  }
  return "";
}

void print_vector(const fixture::ObjectiveMetrics& metrics) {
  std::cout << '[';
  for (std::size_t index = 0;
       index < metrics.scenario_peak_cpu_ppm.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << metrics.scenario_peak_cpu_ppm[index];
  }
  std::cout << ']';
}

void print_metrics(const fixture::ObjectiveMetrics& metrics) {
  std::cout << "\"scenario_peak_cpu_ppm\":";
  print_vector(metrics);
  const auto mean = static_cast<double>(metrics.nominal_peak_sum_ppm) /
                    static_cast<double>(metrics.scenario_peak_cpu_ppm.size());
  std::cout << ",\"nominal_peak_sum_ppm\":"
            << metrics.nominal_peak_sum_ppm
            << ",\"nominal_mean_peak_ppm\":" << std::fixed
            << std::setprecision(2) << mean
            << ",\"worst_scenario_peak_ppm\":"
            << metrics.worst_scenario_peak_ppm;
}

bool print_enumeration(const fixture::ObjectiveKind objective) {
  const auto result = fixture::enumerate(objective);
  std::cout << "{\"schema_version\":1,\"fixture\":\"objective-isolation-a-b-x-v1\""
            << ",\"record_type\":\"enumeration\",\"objective\":\""
            << objective_name(objective) << "\",\"status\":\""
            << enumeration_name(result.status) << "\",\"x_node\":";
  if (result.mapping.has_value() && result.metrics.has_value()) {
    std::cout << '"' << x_node(*result.mapping) << "\"";
  } else {
    std::cout << "null";
  }
  std::cout << ",\"assignments_evaluated\":" << result.assignments_evaluated
            << ",\"feasible_assignments\":" << result.feasible_assignments
            << ',';
  if (result.metrics.has_value()) {
    print_metrics(*result.metrics);
  } else {
    std::cout << "\"scenario_peak_cpu_ppm\":null"
                 ",\"nominal_peak_sum_ppm\":null"
                 ",\"nominal_mean_peak_ppm\":null"
                 ",\"worst_scenario_peak_ppm\":null";
  }
  std::cout << ",\"tie_break\":\"secondary objective then first canonical assignment order\"}\n";
  return result.status == fixture::EnumerationStatus::Optimal;
}

int print_candidate(const std::string& candidate_x_node) {
  const auto evaluation =
      fixture::evaluate_mapping(fixture::make_mapping(candidate_x_node));
  std::cout << "{\"schema_version\":1,\"fixture\":\"objective-isolation-a-b-x-v1\""
            << ",\"record_type\":\"candidate_validation\",\"x_node\":\""
            << candidate_x_node << "\",\"validation_status\":\""
            << validation_name(evaluation.validation.status) << "\"";
  if (evaluation.metrics.has_value()) {
    std::cout << ',';
    print_metrics(*evaluation.metrics);
  } else {
    std::cout << ",\"scenario_peak_cpu_ppm\":null"
                 ",\"nominal_peak_sum_ppm\":null"
                 ",\"nominal_mean_peak_ppm\":null"
                 ",\"worst_scenario_peak_ppm\":null";
  }
  std::cout << "}\n";
  return evaluation.validation.feasible() ? 0 : 1;
}

}

int main(const int argc, char** argv) {
  try {
    const auto options = parse(argc, argv);
    if (options.candidate_x_node.has_value()) {
      return print_candidate(*options.candidate_x_node);
    }
    if (options.objective.has_value()) {
      return print_enumeration(*options.objective) ? 0 : 1;
    } else {
      const auto nominal =
          print_enumeration(fixture::ObjectiveKind::NominalMeanPeak);
      const auto robust =
          print_enumeration(fixture::ObjectiveKind::RobustWorstPeak);
      return nominal && robust ? 0 : 1;
    }
  } catch (const std::invalid_argument& error) {
    if (std::string_view{error.what()}.empty()) return 0;
    std::cerr << "mapping_objective_fixture: " << error.what() << '\n';
    usage(std::cerr);
    return 2;
  }
}
