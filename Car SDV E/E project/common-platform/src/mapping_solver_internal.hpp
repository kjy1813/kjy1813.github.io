#pragma once

#include "ee/mapping_solver.hpp"

#include <cstdint>
#include <optional>

namespace zonalsdv::ee::detail {

[[nodiscard]] bool checked_add(std::uint64_t left, std::uint64_t right,
                               std::uint64_t& result) noexcept;

[[nodiscard]] bool checked_multiply(std::uint64_t left, std::uint64_t right,
                                     std::uint64_t& result) noexcept;

[[nodiscard]] MappingSolverInputValidation validate_solver_numeric_range(
    const MappingSolverInput& input);

[[nodiscard]] std::optional<MappingSolverObjectiveValue>
evaluate_solver_objective(const MappingSolverInput& input,
                          const FunctionMapping& mapping);

}
