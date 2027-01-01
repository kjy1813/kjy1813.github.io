#pragma once

#include "mapping_baseline_internal.hpp"

namespace zonalsdv::ee::detail {

GreedyRouteLookupResult bounded_bfs_route_lookup(
    const MappingProblem& problem, std::size_t source_node,
    std::size_t destination_node, PathExplorationBudget& budget);

GreedyMappingExecution communication_aware_greedy_mapping_with_lookup(
    const MappingProblem& problem, GreedySearchLimits limits,
    GreedyRouteLookup route_lookup);

}
