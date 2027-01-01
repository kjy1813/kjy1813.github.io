#pragma once

#include "mapping_path_comparison.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace zonalsdv::ee::path_comparison {

struct HistoricalPathLookupResult {
  std::optional<LinkPath> selected_path;
  std::uint64_t materialized_completed_path_count{};
};

HistoricalPathLookupResult
unsafe_historical_first_path_after_complete_preflight(
    const MappingProblem& problem, std::size_t source_node,
    std::size_t destination_node);

}
