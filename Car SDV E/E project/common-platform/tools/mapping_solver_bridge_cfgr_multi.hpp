#pragma once

#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_timing.hpp"

namespace zonalsdv::ee::solver_bridge {

int print_cfgr_multi(const MappingSolverInput& input, const Options& options,
                     BridgeTiming& timing);

}
