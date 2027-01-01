#include "ee/mapping_solver.hpp"

#include "mapping_solver_json_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <ostream>

namespace zonalsdv::ee {
namespace {

const char* input_status_name(const MappingSolverInputStatus status) {
  switch (status) {
    case MappingSolverInputStatus::Ready:
      return "ready";
    case MappingSolverInputStatus::InvalidProblem:
      return "invalid_problem";
    case MappingSolverInputStatus::InvalidConfiguration:
      return "invalid_configuration";
    case MappingSolverInputStatus::UnsupportedNumericRange:
      return "unsupported_numeric_range";
  }
  return "invalid_configuration";
}

const char* objective_name(const SolverObjectiveKind kind) {
  switch (kind) {
    case SolverObjectiveKind::NominalWeightedMean:
      return "nominal_weighted_mean";
    case SolverObjectiveKind::RobustWorst:
      return "robust_worst";
  }
  return "unknown";
}

void write_routes(const MappingSolverInput& input, std::ostream& output) {
  output << "\"route_candidates\":[";
  for (std::size_t edge = 0; edge < input.route_candidates.size(); ++edge) {
    if (edge != 0) output << ',';
    output << "{\"edge_index\":" << edge << ",\"candidates\":[";
    const auto& candidates = input.route_candidates[edge].candidates;
    for (std::size_t candidate = 0; candidate < candidates.size(); ++candidate) {
      if (candidate != 0) output << ',';
      const auto& route = candidates[candidate];
      output << "{\"source_node_index\":" << route.source_node_index
             << ",\"destination_node_index\":"
             << route.destination_node_index << ",\"link_indices\":[";
      for (std::size_t link = 0; link < route.link_ids.size(); ++link) {
        if (link != 0) output << ',';
        output << detail::find_id_index(input.problem.links,
                                        route.link_ids[link]);
      }
      output << "]}";
    }
    output << "]}";
  }
  output << ']';
}

void write_objective(const SolverObjectiveConfig& objective,
                     std::ostream& output) {
  output << "\"objective\":{\"kind\":\""
         << objective_name(objective.kind) << "\",\"scenario_weights\":[";
  for (std::size_t index = 0; index < objective.scenario_weights.size();
       ++index) {
    if (index != 0) output << ',';
    output << objective.scenario_weights[index].weight;
  }
  output << "],\"cpu_weight\":" << objective.cpu_weight
         << ",\"traffic_weight\":" << objective.traffic_weight
         << ",\"cpu_scale_ppm\":" << objective.cpu_scale_ppm
         << ",\"traffic_scale_bytes_per_second\":"
         << objective.traffic_scale_bytes_per_second << '}';
}

}

MappingSolverInputValidation write_mapping_solver_json(
    const MappingSolverInput& input, std::ostream& output) {
  const auto validation = validate_mapping_solver_input(input);
  output << "{\"schema_version\":1,\"scope\":\"finite_endpoint_route_candidates\""
         << ",\"input_status\":\"" << input_status_name(validation.status)
         << '"';
  if (validation.status != MappingSolverInputStatus::Ready) {
    output << ",\"detail\":";
    detail::write_json_string(output, validation.detail);
    output << "}\n";
    return validation;
  }
  output << ",\"maximum_exact_integer\":"
         << solver_maximum_exact_integer << ",\"scenarios\":[";
  for (std::size_t index = 0; index < input.problem.scenarios.size(); ++index) {
    if (index != 0) output << ',';
    detail::write_json_string(output, input.problem.scenarios[index].id);
  }
  output << "],";
  detail::write_json_nodes(input.problem, output);
  output << ',';
  detail::write_json_functions(input.problem, output);
  output << ',';
  detail::write_json_edges(input.problem, output);
  output << ',';
  detail::write_json_links_relations(input.problem, output);
  output << ',';
  write_routes(input, output);
  output << ',';
  write_objective(input.objective, output);
  output << "}\n";
  return validation;
}

}
