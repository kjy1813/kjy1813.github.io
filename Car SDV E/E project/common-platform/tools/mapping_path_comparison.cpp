#include "mapping_path_comparison.hpp"
#include "mapping_path_reference.hpp"

#include "mapping_baseline_internal.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace zonalsdv::ee::detail::reference_0d66168 {
namespace {

// Verbatim canonical_paths reference from mapping_routing.cpp at 0d66168.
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

}

namespace zonalsdv::ee::path_comparison {
namespace {

using Clock = std::chrono::steady_clock;

std::uint64_t elapsed_ns(const Clock::time_point before) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before)
          .count());
}

GuardResult guard_reference(const MappingProblem& problem,
                            const Config& config) {
  detail::PathExplorationBudget budget{config.maximum_guard_steps};
  GuardResult result;
  bool path_limit_reached = false;
  const auto before = Clock::now();
  const auto status = detail::visit_canonical_paths(
      problem, 0, problem.nodes.size() - 1, budget,
      [&](const detail::LinkPath&) {
        if (result.completed_paths == config.maximum_reference_paths) {
          path_limit_reached = true;
          return false;
        }
        ++result.completed_paths;
        return true;
      });
  result.elapsed_ns = elapsed_ns(before);
  result.exploration_steps = budget.steps;
  if (status == detail::PathExplorationStatus::LimitReached) {
    result.status = GuardStatus::StepLimitReached;
  } else if (path_limit_reached) {
    result.status = GuardStatus::PathLimitReached;
  }
  return result;
}

MethodResult run_original(const MappingProblem& problem) {
  MethodResult result;
  const auto before = Clock::now();
  auto lookup = unsafe_historical_first_path_after_complete_preflight(
      problem, 0, problem.nodes.size() - 1);
  result.elapsed_ns = elapsed_ns(before);
  result.materialized_completed_path_count =
      lookup.materialized_completed_path_count;
  if (!lookup.selected_path.has_value()) {
    result.status = SearchStatus::NoPath;
  } else {
    result.status = SearchStatus::PathFound;
    result.selected_path = std::move(lookup.selected_path);
  }
  return result;
}

MethodResult run_bfs(const MappingProblem& problem, const Config& config) {
  detail::PathExplorationBudget budget{config.maximum_bfs_steps};
  bool limit_reached = false;
  MethodResult result;
  const auto before = Clock::now();
  result.selected_path = detail::first_canonical_path(
      problem, 0, problem.nodes.size() - 1, budget, limit_reached);
  result.elapsed_ns = elapsed_ns(before);
  result.exploration_steps = budget.steps;
  if (limit_reached) {
    result.status = SearchStatus::StepLimitReached;
    result.selected_path.reset();
  } else if (result.selected_path.has_value()) {
    result.status = SearchStatus::PathFound;
    result.materialized_completed_path_count = 1;
  } else {
    result.status = SearchStatus::NoPath;
  }
  return result;
}

std::optional<bool> compare_routes(const MethodResult& reference,
                                   const MethodResult& bfs) {
  if (reference.status == SearchStatus::PathFound &&
      bfs.status == SearchStatus::PathFound) {
    return reference.selected_path == bfs.selected_path;
  }
  if (reference.status == SearchStatus::NoPath &&
      bfs.status == SearchStatus::NoPath) {
    return true;
  }
  if (reference.status == SearchStatus::NotRun ||
      bfs.status == SearchStatus::StepLimitReached) {
    return std::nullopt;
  }
  return false;
}

}

HistoricalPathLookupResult
unsafe_historical_first_path_after_complete_preflight(
    const MappingProblem& problem, const std::size_t source_node,
    const std::size_t destination_node) {
  auto paths = detail::reference_0d66168::canonical_paths(
      problem, source_node, destination_node);
  HistoricalPathLookupResult result;
  result.materialized_completed_path_count = paths.size();
  if (!paths.empty()) result.selected_path = std::move(paths.front());
  return result;
}

ComparisonResult run(const Config& config) {
  ComparisonResult result;
  result.config = config;
  result.problem = make_fixture(config);
  result.reference_guard = guard_reference(result.problem, config);

  const bool reference_safe =
      result.reference_guard.status == GuardStatus::Complete;
  if (reference_safe && config.order == RunOrder::ReferenceFirst) {
    result.original_reference = run_original(result.problem);
    result.bounded_bfs = run_bfs(result.problem, config);
  } else if (reference_safe) {
    result.bounded_bfs = run_bfs(result.problem, config);
    result.original_reference = run_original(result.problem);
  } else {
    result.bounded_bfs = run_bfs(result.problem, config);
  }
  result.routes_equivalent =
      compare_routes(result.original_reference, result.bounded_bfs);
  result.search_truncated = !reference_safe ||
                            result.bounded_bfs.status ==
                                SearchStatus::StepLimitReached;
  return result;
}

}
