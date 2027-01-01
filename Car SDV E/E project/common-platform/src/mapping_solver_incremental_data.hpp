#pragma once

#include "ee/mapping_solver.hpp"

#include <vector>

namespace zonalsdv::ee::detail {

void build_incremental_objective_contributions(
    const MappingSolverInput& input,
    std::vector<std::vector<std::vector<std::uint64_t>>>& function_cpu,
    std::vector<std::vector<std::uint64_t>>& edge_traffic,
    std::vector<std::vector<std::vector<std::size_t>>>& route_links);

}
