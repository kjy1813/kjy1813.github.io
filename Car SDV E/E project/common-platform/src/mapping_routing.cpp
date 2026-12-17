#include "mapping_baseline_internal.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace zonalsdv::ee::detail {
namespace {

struct PathSearchState {
  const MappingProblem& problem;
  std::size_t destination_node;
  std::vector<bool> visited;
  LinkPath current_path;
  std::vector<LinkPath> paths;
};

void enumerate_paths_from(PathSearchState& state,
                          const std::size_t current_node) {
  if (current_node == state.destination_node) {
    state.paths.push_back(state.current_path);
    return;
  }
  for (std::size_t link_index = 0; link_index < state.problem.links.size();
       ++link_index) {
    const auto& link = state.problem.links[link_index];
    if (link.source_node_id != state.problem.nodes[current_node].id) continue;
    const auto next_node =
        find_id_index(state.problem.nodes, link.destination_node_id);
    if (state.visited[next_node]) continue;
    state.visited[next_node] = true;
    state.current_path.push_back(link_index);
    enumerate_paths_from(state, next_node);
    state.current_path.pop_back();
    state.visited[next_node] = false;
  }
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

std::vector<LinkPath> canonical_paths(const MappingProblem& problem,
                                      const std::size_t source_node,
                                      const std::size_t destination_node) {
  if (source_node == destination_node) return {LinkPath{}};
  PathSearchState state{problem, destination_node,
                        std::vector<bool>(problem.nodes.size(), false), {}, {}};
  state.visited[source_node] = true;
  enumerate_paths_from(state, source_node);
  std::stable_sort(state.paths.begin(), state.paths.end(),
                   [](const LinkPath& left, const LinkPath& right) {
                     return left.size() < right.size();
                   });
  return state.paths;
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

bool add_canonical_routes(const MappingProblem& problem,
                          const std::vector<std::size_t>& nodes,
                          FunctionMapping& mapping) {
  for (const auto& edge : problem.edges) {
    const auto source_function =
        find_id_index(problem.functions, edge.source_function_id);
    const auto destination_function =
        find_id_index(problem.functions, edge.destination_function_id);
    const auto paths = canonical_paths(problem, nodes[source_function],
                                       nodes[destination_function]);
    if (paths.empty()) return false;
    EdgeRoute route{edge.id, {}};
    for (const auto link_index : paths.front()) {
      route.link_ids.push_back(problem.links[link_index].id);
    }
    mapping.routes.push_back(std::move(route));
  }
  return true;
}

}
