#include "route_bridge.hpp"
#include "mapping_validator_internal.hpp"
#include "mapping_solver_internal.hpp"
#include <utility>

namespace zonalsdv::ee::dev03 {
RouteBridge::RouteBridge(MappingSolverInput input, RouteOptions options)
    : input_(std::move(input)), input_validation_(validate_mapping_solver_input(input_)),
      engine_(input_.problem, {}, options) {}

std::optional<Result> RouteBridge::evaluate_indices(const std::vector<std::size_t>& assignments,
                                                    const std::vector<std::size_t>& routes) {
  rollback();
  if (input_validation_.status != MappingSolverInputStatus::Ready ||
      assignments.size() != input_.problem.functions.size() ||
      routes.size() != input_.problem.edges.size()) return std::nullopt;
  FunctionMapping mapping;
  for (std::size_t function = 0; function < assignments.size(); ++function) {
    if (assignments[function] >= input_.problem.nodes.size()) return std::nullopt;
    mapping.assignments.push_back({input_.problem.functions[function].id,
                                   input_.problem.nodes[assignments[function]].id});
  }
  for (std::size_t edge = 0; edge < routes.size(); ++edge) {
    const auto& spec = input_.problem.edges[edge];
    const auto source = detail::find_id_index(input_.problem.functions, spec.source_function_id);
    const auto destination = detail::find_id_index(input_.problem.functions, spec.destination_function_id);
    const auto& candidates = input_.route_candidates[edge].candidates;
    if (routes[edge] >= candidates.size()) return std::nullopt;
    const auto& route = candidates[routes[edge]];
    if (route.source_node_index != assignments[source] ||
        route.destination_node_index != assignments[destination]) return std::nullopt;
    mapping.routes.push_back({spec.id, route.link_ids});
  }
  auto result = engine_.evaluate(mapping);
  pending_mapping_ = std::move(mapping);
  return result;
}
std::optional<MappingSolverObjectiveValue> RouteBridge::pending_objective() const {
  if (!pending_mapping_) return std::nullopt;
  return detail::evaluate_solver_objective(input_, *pending_mapping_);
}
bool RouteBridge::commit() {
  const auto committed = engine_.commit();
  if (committed) pending_mapping_.reset();
  return committed;
}
bool RouteBridge::commit_verified() {
  if (!pending_mapping_) return false;
  if (!validate_mapping(input_.problem, *pending_mapping_).feasible()) {
    rollback();
    return false;
  }
  return commit();
}
void RouteBridge::rollback() { engine_.rollback(); pending_mapping_.reset(); }
}
