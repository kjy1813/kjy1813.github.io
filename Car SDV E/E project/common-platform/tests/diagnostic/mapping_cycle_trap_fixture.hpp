#pragma once

#include "ee/mapping_solver.hpp"

#include <cstddef>
#include <vector>

namespace zonalsdv::ee::mapping_cycle_trap_fixture {

struct Fixture {
  MappingSolverInput input;
  std::vector<std::vector<std::size_t>> assignments;
  std::vector<std::size_t> initial_assignment;
  std::vector<std::size_t> cycle_assignment;
};

[[nodiscard]] Fixture make_fixture();

[[nodiscard]] SolverCandidateResult evaluate_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment);

}
