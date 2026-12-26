#pragma once

#include "ee/mapping_solver.hpp"

namespace zonalsdv::ee::solver_bridge {

[[nodiscard]] const char* local_search_status_name(
    ScenarioAwareSearchStatus status);

void print_start_telemetry(const ScenarioAwareSearchResult& result);

}
