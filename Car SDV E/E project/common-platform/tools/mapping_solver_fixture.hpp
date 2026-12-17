#pragma once

#include "ee/mapping_solver.hpp"

#include <string_view>

namespace zonalsdv::ee::solver_fixture {

[[nodiscard]] MappingSolverInput make_input(
    std::string_view fixture_name, SolverObjectiveKind objective);

}
