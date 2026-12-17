#include "mapping_baseline_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void add_node(zonalsdv::ee::MappingProblem& problem, const std::string& id) {
  problem.nodes.push_back({id, 1, 1, {}, {}, "fault-" + id});
}

void add_link(zonalsdv::ee::MappingProblem& problem, const std::string& source,
              const std::string& destination) {
  problem.links.push_back(
      {source + "-to-" + destination, source, destination, 1});
}

zonalsdv::ee::MappingProblem make_sparse_problem() {
  zonalsdv::ee::MappingProblem problem;
  for (const auto* id : {"source", "a", "b", "dead", "sink"}) {
    add_node(problem, id);
  }
  add_link(problem, "source", "a");
  add_link(problem, "a", "b");
  add_link(problem, "source", "dead");
  add_link(problem, "b", "sink");
  add_link(problem, "dead", "source");
  return problem;
}

zonalsdv::ee::MappingProblem make_dense_tie_problem() {
  zonalsdv::ee::MappingProblem problem;
  for (const auto* id : {"source", "a", "b", "c", "d", "sink"}) {
    add_node(problem, id);
  }
  const std::vector<std::string> middle_nodes = {"a", "b", "c", "d"};
  for (const auto& node : middle_nodes) add_link(problem, "source", node);
  for (const auto& source : middle_nodes) {
    for (const auto& destination : middle_nodes) {
      if (source != destination) add_link(problem, source, destination);
    }
  }
  for (const auto& node : middle_nodes) add_link(problem, node, "sink");
  return problem;
}

zonalsdv::ee::MappingProblem make_unreachable_problem() {
  zonalsdv::ee::MappingProblem problem;
  for (const auto* id : {"source", "a", "b", "sink"}) {
    add_node(problem, id);
  }
  add_link(problem, "source", "a");
  add_link(problem, "a", "b");
  add_link(problem, "b", "a");
  add_link(problem, "sink", "source");
  return problem;
}

struct SearchResult {
  std::optional<zonalsdv::ee::detail::LinkPath> path;
  std::uint64_t steps;
  bool limit_reached;
};

SearchResult reference_first_path(const zonalsdv::ee::MappingProblem& problem,
                                  const std::size_t source,
                                  const std::size_t destination,
                                  const std::uint64_t maximum_steps) {
  zonalsdv::ee::detail::PathExplorationBudget budget{maximum_steps};
  std::optional<zonalsdv::ee::detail::LinkPath> path;
  const auto status = zonalsdv::ee::detail::visit_canonical_paths(
      problem, source, destination, budget,
      [&](const zonalsdv::ee::detail::LinkPath& candidate) {
        path = candidate;
        return false;
      });
  return {path, budget.steps,
          status == zonalsdv::ee::detail::PathExplorationStatus::LimitReached};
}

SearchResult first_path(const zonalsdv::ee::MappingProblem& problem,
                        const std::size_t source,
                        const std::size_t destination,
                        const std::uint64_t maximum_steps) {
  zonalsdv::ee::detail::PathExplorationBudget budget{maximum_steps};
  bool limit_reached = false;
  auto path = zonalsdv::ee::detail::first_canonical_path(
      problem, source, destination, budget, limit_reached);
  return {path, budget.steps, limit_reached};
}

bool matches_reference_for_all_pairs(
    const zonalsdv::ee::MappingProblem& problem) {
  for (std::size_t source = 0; source < problem.nodes.size(); ++source) {
    for (std::size_t destination = 0; destination < problem.nodes.size();
         ++destination) {
      const auto reference =
          reference_first_path(problem, source, destination, 1'000'000);
      const auto first = first_path(problem, source, destination, 1'000'000);
      const auto second = first_path(problem, source, destination, 1'000'000);
      if (reference.limit_reached || first.limit_reached ||
          second.limit_reached || first.path != reference.path ||
          second.path != first.path || second.steps != first.steps) {
        return false;
      }
    }
  }
  return true;
}

void test_matches_reference_for_sparse_and_dense_graphs() {
  const auto sparse = make_sparse_problem();
  const auto sparse_reference = reference_first_path(sparse, 0, 4, 10'000);
  const auto sparse_actual = first_path(sparse, 0, 4, 10'000);
  check(matches_reference_for_all_pairs(sparse) &&
            sparse_actual.path == sparse_reference.path &&
            sparse_actual.path ==
                std::optional<zonalsdv::ee::detail::LinkPath>{{0, 1, 3}} &&
            !sparse_actual.limit_reached,
        "bounded first path matches every sparse reference pair");

  const auto dense = make_dense_tie_problem();
  const auto dense_reference = reference_first_path(dense, 0, 5, 10'000);
  const auto dense_first = first_path(dense, 0, 5, 10'000);
  check(matches_reference_for_all_pairs(dense) &&
            dense_first.path == dense_reference.path &&
            dense_first.path ==
                std::optional<zonalsdv::ee::detail::LinkPath>{{0, 16}} &&
            !dense_first.limit_reached,
        "bounded first path matches dense pairs and stable link-vector ties");
}

void test_bfs_cap_and_completion_semantics() {
  const auto dense = make_dense_tie_problem();
  const auto exact = first_path(dense, 0, 5, 37);
  const auto short_budget = first_path(dense, 0, 5, 36);
  const auto reference = reference_first_path(dense, 0, 5, 37);
  check(exact.path ==
                std::optional<zonalsdv::ee::detail::LinkPath>{{0, 16}} &&
            exact.steps == 37 && !exact.limit_reached &&
            !short_budget.path.has_value() && short_budget.steps == 36 &&
            short_budget.limit_reached && !reference.path.has_value() &&
            reference.limit_reached,
        "BFS succeeds exactly at its cap while the hop-iterative reference stops");

  const auto unreachable = make_unreachable_problem();
  const auto complete = first_path(unreachable, 0, 3, 12);
  const auto incomplete = first_path(unreachable, 0, 3, 11);
  check(!complete.path.has_value() && complete.steps == 12 &&
            !complete.limit_reached && !incomplete.path.has_value() &&
            incomplete.steps == 11 && incomplete.limit_reached,
        "BFS distinguishes exact complete exhaustion from truncation");

  const auto colocated = first_path(unreachable, 0, 0, 0);
  check(colocated.path.has_value() && colocated.path->empty() &&
            colocated.steps == 0 && !colocated.limit_reached,
        "colocated routing remains complete without spending budget");
}

}

int main() {
  test_matches_reference_for_sparse_and_dense_graphs();
  test_bfs_cap_and_completion_semantics();
  return failures == 0 ? 0 : 1;
}
