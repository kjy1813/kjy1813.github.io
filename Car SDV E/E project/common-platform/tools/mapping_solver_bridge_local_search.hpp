#pragma once

#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_timing.hpp"

namespace zonalsdv::ee::solver_bridge {

[[nodiscard]] int print_local_search(const MappingSolverInput& input,
                                     const Options& options,
                                     BridgeTiming& timing);

}
