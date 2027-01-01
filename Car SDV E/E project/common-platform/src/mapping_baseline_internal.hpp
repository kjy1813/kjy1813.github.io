#pragma once

#include "mapping_validator_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace zonalsdv::ee::detail {

using LinkPath = std::vector<std::size_t>;

struct CandidatePlacement {
  std::size_t function_index;
  std::size_t node_index;
};

struct PathExplorationBudget {
  std::uint64_t maximum_steps;
  std::uint64_t steps{};
};

struct GreedyRouteLookupResult {
  std::optional<LinkPath> selected_path;
  bool limit_reached{};
  std::uint64_t materialized_completed_path_count{};
};

using GreedyRouteLookup = GreedyRouteLookupResult (*)(
    const MappingProblem&, std::size_t, std::size_t, PathExplorationBudget&);

struct GreedyMappingExecution {
  MappingCandidateResult candidate;
  std::optional<MappingMetrics> metrics;
  std::uint64_t routing_elapsed_ns{};
  std::uint64_t validation_evaluation_elapsed_ns{};
  std::uint64_t route_lookup_calls{};
  std::uint64_t materialized_completed_path_count{};
};

enum class PathExplorationStatus {
  Complete,
  VisitorStopped,
  LimitReached,
};

enum class CanonicalRouteStatus {
  Complete,
  NoPath,
  LimitReached,
};

MappingCandidateResult invalid_problem_result(
    MappingValidationReport validation);

std::optional<MappingValidationReport> validate_problem(
    const MappingProblem& problem);

std::optional<std::uint64_t> assignment_combination_count(
    const MappingProblem& problem);

PathExplorationStatus visit_canonical_paths(
    const MappingProblem& problem, std::size_t source_node,
    std::size_t destination_node, PathExplorationBudget& budget,
    const std::function<bool(const LinkPath&)>& visitor);

std::optional<LinkPath> first_canonical_path(
    const MappingProblem& problem, std::size_t source_node,
    std::size_t destination_node, PathExplorationBudget& budget,
    bool& limit_reached);

GreedyRouteLookupResult timed_greedy_route_lookup(
    const MappingProblem& problem, std::size_t source_node,
    std::size_t destination_node, PathExplorationBudget& budget,
    GreedyRouteLookup route_lookup, GreedyMappingExecution* execution);

FunctionMapping mapping_from_nodes(const MappingProblem& problem,
                                   const std::vector<std::size_t>& nodes);

CanonicalRouteStatus add_canonical_routes(
    const MappingProblem& problem, const std::vector<std::size_t>& nodes,
    PathExplorationBudget& budget, GreedyRouteLookup route_lookup,
    GreedyMappingExecution* execution, FunctionMapping& mapping);

}
