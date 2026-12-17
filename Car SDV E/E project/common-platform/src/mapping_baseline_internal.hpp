#pragma once

#include "mapping_validator_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace zonalsdv::ee::detail {

using LinkPath = std::vector<std::size_t>;

struct CandidatePlacement {
  std::size_t function_index;
  std::size_t node_index;
};

MappingCandidateResult invalid_problem_result(
    MappingValidationReport validation);

std::optional<MappingValidationReport> validate_problem(
    const MappingProblem& problem);

std::optional<std::uint64_t> assignment_combination_count(
    const MappingProblem& problem);

std::vector<LinkPath> canonical_paths(const MappingProblem& problem,
                                      std::size_t source_node,
                                      std::size_t destination_node);

FunctionMapping mapping_from_nodes(const MappingProblem& problem,
                                   const std::vector<std::size_t>& nodes);

bool add_canonical_routes(const MappingProblem& problem,
                          const std::vector<std::size_t>& nodes,
                          FunctionMapping& mapping);

}
