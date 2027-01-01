#include "mapping_greedy_comparison.hpp"

#include "mapping_greedy_equivalence.hpp"
#include "mapping_greedy_internal.hpp"
#include "mapping_path_reference.hpp"

#include <chrono>
#include <utility>

namespace zonalsdv::ee::greedy_comparison {
namespace {

using Clock = std::chrono::steady_clock;

std::uint64_t elapsed_ns(const Clock::time_point before) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - before)
          .count());
}

ReferenceGuardResult guard_reference(const MappingProblem& problem,
                                     const Config& config) {
  zonalsdv::ee::detail::PathExplorationBudget budget{
      config.maximum_guard_steps};
  ReferenceGuardResult result;
  bool path_limit_reached = false;
  const auto before = Clock::now();
  for (std::size_t source = 0; source < problem.nodes.size(); ++source) {
    for (std::size_t destination = 0; destination < problem.nodes.size();
         ++destination) {
      ++result.node_pairs_checked;
      const auto status = zonalsdv::ee::detail::visit_canonical_paths(
          problem, source, destination, budget,
          [&](const zonalsdv::ee::detail::LinkPath&) {
            if (result.completed_paths == config.maximum_reference_paths) {
              path_limit_reached = true;
              return false;
            }
            ++result.completed_paths;
            return true;
          });
      if (status ==
          zonalsdv::ee::detail::PathExplorationStatus::LimitReached) {
        result.status = GuardStatus::StepLimitReached;
        result.elapsed_ns = elapsed_ns(before);
        result.exploration_steps = budget.steps;
        return result;
      }
      if (path_limit_reached) {
        result.status = GuardStatus::PathLimitReached;
        result.elapsed_ns = elapsed_ns(before);
        result.exploration_steps = budget.steps;
        return result;
      }
    }
  }
  result.elapsed_ns = elapsed_ns(before);
  result.exploration_steps = budget.steps;
  return result;
}

zonalsdv::ee::detail::GreedyRouteLookupResult historical_route_lookup(
    const MappingProblem& problem, const std::size_t source_node,
    const std::size_t destination_node,
    zonalsdv::ee::detail::PathExplorationBudget&) {
  auto lookup =
      path_comparison::unsafe_historical_first_path_after_complete_preflight(
          problem, source_node, destination_node);
  return {std::move(lookup.selected_path), false,
          lookup.materialized_completed_path_count};
}

MethodResult run_method(const MappingProblem& problem,
                        const GreedySearchLimits limits,
                        const zonalsdv::ee::detail::GreedyRouteLookup lookup) {
  const auto before = Clock::now();
  auto execution =
      zonalsdv::ee::detail::communication_aware_greedy_mapping_with_lookup(
          problem, limits, lookup);
  MethodResult result;
  result.status = MethodStatus::Completed;
  result.mapping_wall_elapsed_ns = elapsed_ns(before);
  result.routing_elapsed_ns = execution.routing_elapsed_ns;
  result.validation_evaluation_elapsed_ns =
      execution.validation_evaluation_elapsed_ns;
  result.route_lookup_calls = execution.route_lookup_calls;
  result.materialized_completed_path_count =
      execution.materialized_completed_path_count;
  result.candidate = std::move(execution.candidate);
  result.metrics = std::move(execution.metrics);
  return result;
}

std::optional<bool> compare_mapping_part(
    const MethodResult& reference, const MethodResult& bfs,
    bool (*comparison)(const FunctionMapping&, const FunctionMapping&)) {
  if (reference.status == MethodStatus::NotRun ||
      bfs.status == MethodStatus::NotRun) {
    return std::nullopt;
  }
  const auto& left = reference.candidate.mapping;
  const auto& right = bfs.candidate.mapping;
  if (left.has_value() != right.has_value()) return false;
  return !left.has_value() || comparison(*left, *right);
}

void compare_outputs(ComparisonResult& result) {
  if (result.original_reference.status == MethodStatus::NotRun ||
      result.bounded_bfs.status == MethodStatus::NotRun) {
    return;
  }
  const auto& reference = result.original_reference;
  const auto& bfs = result.bounded_bfs;
  result.assignments_equivalent = compare_mapping_part(
      reference, bfs, detail::same_assignments);
  result.routes_equivalent =
      compare_mapping_part(reference, bfs, detail::same_routes);
  result.validation_equivalent = detail::same_validation(
      reference.candidate.validation, bfs.candidate.validation);
  result.objective_equivalent =
      detail::same_cost(reference.candidate.cost, bfs.candidate.cost);
  result.metrics_equivalent = detail::same_metrics(reference.metrics, bfs.metrics);
  result.candidate_equivalent =
      reference.candidate.status == bfs.candidate.status &&
      *result.assignments_equivalent && *result.routes_equivalent &&
      *result.validation_equivalent && *result.objective_equivalent &&
      *result.metrics_equivalent;
  result.comparison_complete = true;
}

}

ComparisonResult run(const Config& config) {
  ComparisonResult result;
  result.config = config;
  result.problem = zonalsdv::ee::greedy_comparison::make_fixture(config);
  result.reference_guard = guard_reference(result.problem, config);
  const auto reference_safe =
      result.reference_guard.status == GuardStatus::Complete;
  const GreedySearchLimits bfs_limits{config.maximum_bfs_steps};
  const GreedySearchLimits reference_limits{0};

  if (reference_safe && config.order == RunOrder::ReferenceFirst) {
    result.original_reference =
        run_method(result.problem, reference_limits, historical_route_lookup);
    result.bounded_bfs = run_method(
        result.problem, bfs_limits,
        zonalsdv::ee::detail::bounded_bfs_route_lookup);
  } else if (reference_safe) {
    result.bounded_bfs = run_method(
        result.problem, bfs_limits,
        zonalsdv::ee::detail::bounded_bfs_route_lookup);
    result.original_reference =
        run_method(result.problem, reference_limits, historical_route_lookup);
  } else {
    result.bounded_bfs = run_method(
        result.problem, bfs_limits,
        zonalsdv::ee::detail::bounded_bfs_route_lookup);
  }
  result.search_truncated =
      !reference_safe || result.bounded_bfs.candidate.path_exploration_limit_reached;
  if (!result.search_truncated) compare_outputs(result);
  return result;
}

const char* method_status_name(const MethodStatus status) noexcept {
  return status == MethodStatus::Completed ? "Completed" : "NotRun";
}

}
