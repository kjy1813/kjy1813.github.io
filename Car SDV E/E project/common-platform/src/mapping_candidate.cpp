#include "mapping_validator_internal.hpp"

#include <set>

namespace zonalsdv::ee::detail {

void validate_mapping_shape(ValidationContext& context) {
  for (const auto& assignment : context.mapping.assignments) {
    const auto function_index = find_id_index(context.problem.functions,
                                              assignment.function_id);
    if (function_index == context.problem.functions.size()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::UnknownAssignedFunction,
                 assignment.function_id, std::nullopt, 0, 0});
      continue;
    }
    const auto node_index = find_id_index(context.problem.nodes, assignment.node_id);
    if (node_index == context.problem.nodes.size()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::UnknownAssignedNode, assignment.node_id,
                 std::nullopt, 0, 0});
      continue;
    }
    if (context.node_by_function[function_index].has_value()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::DuplicateAssignment, assignment.function_id,
                 std::nullopt, 0, 0});
      continue;
    }
    context.node_by_function[function_index] = node_index;
  }
  for (std::size_t index = 0; index < context.node_by_function.size(); ++index) {
    if (!context.node_by_function[index].has_value()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::MissingAssignment,
                 context.problem.functions[index].id, std::nullopt, 0, 0});
    }
  }

  for (const auto& route : context.mapping.routes) {
    const auto edge_index = find_id_index(context.problem.edges, route.edge_id);
    if (edge_index == context.problem.edges.size()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::UnknownRouteEdge, route.edge_id,
                 std::nullopt, 0, 0});
      continue;
    }
    if (context.route_by_edge[edge_index] != nullptr) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::DuplicateRoute, route.edge_id,
                 std::nullopt, 0, 0});
      continue;
    }
    context.route_by_edge[edge_index] = &route;
  }

  for (std::size_t edge_index = 0;
       edge_index < context.problem.edges.size(); ++edge_index) {
    const auto& edge = context.problem.edges[edge_index];
    const auto* route = context.route_by_edge[edge_index];
    if (route == nullptr) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::MissingRoute, edge.id, std::nullopt, 0, 0});
      continue;
    }
    const auto source_index = find_id_index(context.problem.functions,
                                            edge.source_function_id);
    const auto destination_index = find_id_index(context.problem.functions,
                                                 edge.destination_function_id);
    if (!context.node_by_function[source_index].has_value() ||
        !context.node_by_function[destination_index].has_value()) {
      continue;
    }
    const auto source_node_index = *context.node_by_function[source_index];
    const auto destination_node_index = *context.node_by_function[destination_index];
    if (source_node_index == destination_node_index) {
      if (!route->link_ids.empty()) {
        add_issue(context.mapping_issues,
                  {MappingIssueCode::RouteEndpointMismatch, edge.id,
                   std::nullopt, 0, 0});
      }
      continue;
    }
    if (route->link_ids.empty()) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::RouteEndpointMismatch, edge.id,
                 std::nullopt, 0, 0});
      continue;
    }

    auto current_node_id = context.problem.nodes[source_node_index].id;
    std::set<std::string> visited_nodes{current_node_id};
    bool path_valid = true;
    for (const auto& link_id : route->link_ids) {
      const auto link_index = find_id_index(context.problem.links, link_id);
      if (link_index == context.problem.links.size()) {
        add_issue(context.mapping_issues,
                  {MappingIssueCode::UnknownRouteLink, link_id,
                   std::nullopt, 0, 0});
        path_valid = false;
        break;
      }
      const auto& link = context.problem.links[link_index];
      if (link.source_node_id != current_node_id) {
        add_issue(context.mapping_issues,
                  {MappingIssueCode::RouteDiscontinuity, edge.id,
                   std::nullopt, 0, 0});
        path_valid = false;
        break;
      }
      current_node_id = link.destination_node_id;
      if (!visited_nodes.insert(current_node_id).second) {
        add_issue(context.mapping_issues,
                  {MappingIssueCode::RouteDiscontinuity, edge.id,
                   std::nullopt, 0, 0});
        path_valid = false;
        break;
      }
    }
    if (path_valid &&
        current_node_id != context.problem.nodes[destination_node_index].id) {
      add_issue(context.mapping_issues,
                {MappingIssueCode::RouteEndpointMismatch, edge.id,
                 std::nullopt, 0, 0});
    }
  }
}

}
