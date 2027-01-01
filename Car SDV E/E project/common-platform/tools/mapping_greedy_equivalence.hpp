#pragma once

#include "ee/mapping.hpp"

namespace zonalsdv::ee::greedy_comparison::detail {

bool same_assignments(const FunctionMapping& left,
                      const FunctionMapping& right);
bool same_routes(const FunctionMapping& left, const FunctionMapping& right);
bool same_validation(const std::optional<MappingValidationReport>& left,
                     const std::optional<MappingValidationReport>& right);
bool same_cost(const std::optional<MappingCost>& left,
               const std::optional<MappingCost>& right);
bool same_metrics(const std::optional<MappingMetrics>& left,
                  const std::optional<MappingMetrics>& right);

}
