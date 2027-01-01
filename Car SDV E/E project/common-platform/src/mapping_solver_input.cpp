#include "mapping_solver_internal.hpp"

#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <set>
#include <string>

namespace zonalsdv::ee {
namespace {

MappingSolverInputValidation invalid(const MappingSolverInputStatus status,
                                     std::string detail) {
  return {status, std::move(detail)};
}

bool contains(const std::vector<std::string>& values, const std::string& value) {
  return std::find(values.begin(), values.end(), value) != values.end();
}

bool route_is_valid(const MappingProblem& problem,
                    const EndpointRouteCandidate& candidate) {
  if (candidate.source_node_index >= problem.nodes.size() ||
      candidate.destination_node_index >= problem.nodes.size()) {
    return false;
  }
  if (candidate.source_node_index == candidate.destination_node_index) {
    return candidate.link_ids.empty();
  }
  if (candidate.link_ids.empty()) return false;
  auto current = problem.nodes[candidate.source_node_index].id;
  std::set<std::string> visited{current};
  for (const auto& link_id : candidate.link_ids) {
    const auto link_index = detail::find_id_index(problem.links, link_id);
    if (link_index == problem.links.size()) return false;
    const auto& link = problem.links[link_index];
    if (link.source_node_id != current ||
        !visited.insert(link.destination_node_id).second) {
      return false;
    }
    current = link.destination_node_id;
  }
  return current == problem.nodes[candidate.destination_node_index].id;
}

MappingSolverInputValidation check_routes(const MappingSolverInput& input) {
  if (input.route_candidates.size() != input.problem.edges.size()) {
    return invalid(MappingSolverInputStatus::InvalidConfiguration,
                   "one route-candidate set is required per edge");
  }
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    const auto& route_set = input.route_candidates[edge_index];
    if (route_set.edge_id != edge.id) {
      return invalid(MappingSolverInputStatus::InvalidConfiguration,
                     "route-candidate sets must follow edge order");
    }
    const auto source = detail::find_id_index(input.problem.functions,
                                              edge.source_function_id);
    const auto destination = detail::find_id_index(
        input.problem.functions, edge.destination_function_id);
    std::set<std::tuple<std::size_t, std::size_t,
                        std::vector<std::string>>>
        unique;
    for (const auto& candidate : route_set.candidates) {
      if (!route_is_valid(input.problem, candidate) ||
          !contains(input.problem.functions[source].allowed_nodes,
                    input.problem.nodes[candidate.source_node_index].id) ||
          !contains(input.problem.functions[destination].allowed_nodes,
                    input.problem.nodes[candidate.destination_node_index].id) ||
          !unique
               .emplace(candidate.source_node_index,
                        candidate.destination_node_index, candidate.link_ids)
               .second) {
        return invalid(MappingSolverInputStatus::InvalidConfiguration,
                       "route candidates must be unique valid endpoint paths");
      }
    }
  }
  return {MappingSolverInputStatus::Ready, {}};
}

MappingSolverInputValidation check_objective(const MappingSolverInput& input) {
  if (input.objective.cpu_scale_ppm == 0 ||
      input.objective.traffic_scale_bytes_per_second == 0 ||
      (input.objective.cpu_weight == 0 && input.objective.traffic_weight == 0) ||
      input.objective.scenario_weights.size() != input.problem.scenarios.size()) {
    return invalid(MappingSolverInputStatus::InvalidConfiguration,
                   "objective scales, weights, and scenarios must be explicit");
  }
  switch (input.objective.kind) {
    case SolverObjectiveKind::NominalWeightedMean:
    case SolverObjectiveKind::RobustWorst:
      break;
    default:
      return invalid(MappingSolverInputStatus::InvalidConfiguration,
                     "unknown objective kind");
  }
  for (std::size_t index = 0; index < input.problem.scenarios.size(); ++index) {
    if (input.objective.scenario_weights[index].scenario_id !=
            input.problem.scenarios[index].id ||
        input.objective.scenario_weights[index].weight == 0) {
      return invalid(MappingSolverInputStatus::InvalidConfiguration,
                     "positive scenario weights must follow scenario order");
    }
  }
  return {MappingSolverInputStatus::Ready, {}};
}

}

MappingSolverInputValidation validate_mapping_solver_input(
    const MappingSolverInput& input) {
  const auto model = validate_mapping(input.problem, {});
  if (model.status == MappingValidationStatus::InvalidModel) {
    return invalid(MappingSolverInputStatus::InvalidProblem,
                   "MappingProblem fails the C++ model validator");
  }
  const auto objective = check_objective(input);
  if (objective.status != MappingSolverInputStatus::Ready) return objective;
  const auto routes = check_routes(input);
  if (routes.status != MappingSolverInputStatus::Ready) return routes;
  return detail::validate_solver_numeric_range(input);
}

}
