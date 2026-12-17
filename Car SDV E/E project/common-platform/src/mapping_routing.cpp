#include "mapping_baseline_internal.hpp"

#include <algorithm>
#include <deque>
#include <limits>
#include <utility>

namespace zonalsdv::ee::detail {
namespace {

struct PathFrame {
  std::size_t node;
  std::size_t next_link;
};

void backtrack(std::vector<PathFrame>& stack, LinkPath& path,
               std::vector<bool>& visited) {
  const auto node = stack.back().node;
  stack.pop_back();
  if (stack.empty()) return;
  visited[node] = false;
  path.pop_back();
}

}

MappingCandidateResult invalid_problem_result(
    MappingValidationReport validation) {
  MappingCandidateResult result;
  result.status = MappingCandidateStatus::InvalidProblem;
  result.validation = std::move(validation);
  return result;
}

std::optional<MappingValidationReport> validate_problem(
    const MappingProblem& problem) {
  auto validation = validate_mapping(problem, {});
  if (validation.status == MappingValidationStatus::InvalidModel) {
    return validation;
  }
  return std::nullopt;
}

std::optional<std::uint64_t> assignment_combination_count(
    const MappingProblem& problem) {
  std::uint64_t count = 1;
  for (const auto& function : problem.functions) {
    if (function.allowed_nodes.size() >
        std::numeric_limits<std::uint64_t>::max() / count) {
      return std::nullopt;
    }
    count *= function.allowed_nodes.size();
  }
  return count;
}

PathExplorationStatus visit_canonical_paths(
    const MappingProblem& problem, const std::size_t source_node,
    const std::size_t destination_node, PathExplorationBudget& budget,
    const std::function<bool(const LinkPath&)>& visitor) {
  if (source_node == destination_node) {
    return visitor(LinkPath{}) ? PathExplorationStatus::Complete
                               : PathExplorationStatus::VisitorStopped;
  }
  for (std::size_t target_hops = 1; target_hops < problem.nodes.size();
       ++target_hops) {
    std::vector<bool> visited(problem.nodes.size(), false);
    visited[source_node] = true;
    LinkPath path;
    std::vector<PathFrame> stack{{source_node, 0}};
    while (!stack.empty()) {
      auto& frame = stack.back();
      if (frame.node == destination_node || path.size() == target_hops) {
        if (frame.node == destination_node && path.size() == target_hops &&
            !visitor(path)) {
          return PathExplorationStatus::VisitorStopped;
        }
        backtrack(stack, path, visited);
        continue;
      }
      if (frame.next_link == problem.links.size()) {
        backtrack(stack, path, visited);
        continue;
      }
      if (budget.steps == budget.maximum_steps) {
        return PathExplorationStatus::LimitReached;
      }
      const auto link_index = frame.next_link++;
      ++budget.steps;
      const auto& link = problem.links[link_index];
      if (link.source_node_id != problem.nodes[frame.node].id) continue;
      const auto next_node =
          find_id_index(problem.nodes, link.destination_node_id);
      if (visited[next_node]) continue;
      visited[next_node] = true;
      path.push_back(link_index);
      stack.push_back({next_node, 0});
    }
  }
  return PathExplorationStatus::Complete;
}

std::optional<LinkPath> first_canonical_path(
    const MappingProblem& problem, const std::size_t source_node,
    const std::size_t destination_node, PathExplorationBudget& budget,
    bool& limit_reached) {
  limit_reached = false;
  if (source_node == destination_node) return LinkPath{};

  std::vector<bool> discovered(problem.nodes.size(), false);
  std::vector<std::size_t> predecessor_nodes(problem.nodes.size());
  std::vector<std::size_t> predecessor_links(problem.nodes.size());
  std::deque<std::size_t> frontier;
  discovered[source_node] = true;
  frontier.push_back(source_node);

  while (!frontier.empty()) {
    const auto current_node = frontier.front();
    frontier.pop_front();
    for (std::size_t link_index = 0; link_index < problem.links.size();
         ++link_index) {
      if (budget.steps == budget.maximum_steps) {
        limit_reached = true;
        return std::nullopt;
      }
      ++budget.steps;
      const auto& link = problem.links[link_index];
      if (link.source_node_id != problem.nodes[current_node].id) continue;
      const auto next_node =
          find_id_index(problem.nodes, link.destination_node_id);
      if (discovered[next_node]) continue;
      discovered[next_node] = true;
      predecessor_nodes[next_node] = current_node;
      predecessor_links[next_node] = link_index;
      if (next_node == destination_node) {
        LinkPath path;
        for (auto node = destination_node; node != source_node;
             node = predecessor_nodes[node]) {
          path.push_back(predecessor_links[node]);
        }
        std::reverse(path.begin(), path.end());
        return path;
      }
      frontier.push_back(next_node);
    }
  }
  return std::nullopt;
}

FunctionMapping mapping_from_nodes(const MappingProblem& problem,
                                   const std::vector<std::size_t>& nodes) {
  FunctionMapping mapping;
  for (std::size_t index = 0; index < problem.functions.size(); ++index) {
    mapping.assignments.push_back(
        {problem.functions[index].id, problem.nodes[nodes[index]].id});
  }
  return mapping;
}

CanonicalRouteStatus add_canonical_routes(
    const MappingProblem& problem, const std::vector<std::size_t>& nodes,
    PathExplorationBudget& budget, FunctionMapping& mapping) {
  for (const auto& edge : problem.edges) {
    const auto source_function =
        find_id_index(problem.functions, edge.source_function_id);
    const auto destination_function =
        find_id_index(problem.functions, edge.destination_function_id);
    bool limit_reached = false;
    const auto path = first_canonical_path(
        problem, nodes[source_function], nodes[destination_function], budget,
        limit_reached);
    if (limit_reached) return CanonicalRouteStatus::LimitReached;
    if (!path.has_value()) return CanonicalRouteStatus::NoPath;
    EdgeRoute route{edge.id, {}};
    for (const auto link_index : *path) {
      route.link_ids.push_back(problem.links[link_index].id);
    }
    mapping.routes.push_back(std::move(route));
  }
  return CanonicalRouteStatus::Complete;
}

}
