#pragma once
#include "route_bridge.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_internal.hpp"

namespace zonalsdv::ee::dev03 {
class CfgrAdapter {
 public:
  CfgrAdapter(const MappingSolverInput& input, RouteOptions options)
      : input_(input), bridge_(input, options) {}
  SolverCandidateResult evaluate(const std::vector<std::size_t>& assignments,
                                 const std::vector<std::size_t>& routes,
                                 detail::IncrementalObjectiveState* objective,
                                 CfgrMultiSearchResult& counts) {
    auto result = bridge_.evaluate_indices(assignments, routes);
    if (!result || !bridge_.pending_mapping())
      return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt, std::nullopt};
    if (result->plan == Plan::Incremental) ++counts.ace_incremental_calls;
    else { ++counts.ace_full_fallback_calls; ++counts.candidate_mapping_validation_calls; }
    if (result->nonlink == NonlinkPlan::Incremental) ++counts.ace_nonlink_incremental_calls;
    if (result->nonlink == NonlinkPlan::FullFallback) ++counts.ace_nonlink_fallback_calls;
    switch (result->nonlink_fallback_reason) {
      case NonlinkFallbackReason::None: break;
      case NonlinkFallbackReason::InvalidModel: ++counts.ace_nonlink_fallback_invalid_model; break;
      case NonlinkFallbackReason::RouteBounds: ++counts.ace_nonlink_fallback_route_bounds; break;
      case NonlinkFallbackReason::NonlinkBounds: ++counts.ace_nonlink_fallback_nonlink_bounds; break;
      case NonlinkFallbackReason::CandidateShape: ++counts.ace_nonlink_fallback_candidate_shape; break;
      case NonlinkFallbackReason::NoState: ++counts.ace_nonlink_fallback_no_state; break;
      case NonlinkFallbackReason::Policy: ++counts.ace_nonlink_fallback_policy; break;
    }
    counts.ace_nonlink_changed_functions += result->nonlink_work.changed_functions;
    counts.ace_nonlink_cpu_functions += result->nonlink_work.cpu_functions;
    counts.ace_nonlink_memory_functions += result->nonlink_work.memory_functions;
    counts.ace_nonlink_affinity_functions += result->nonlink_work.affinity_functions;
    counts.ace_nonlink_relation_groups += result->nonlink_work.relation_groups;
    counts.ace_nonlink_deadline_functions += result->nonlink_work.deadline_functions;
    auto mapping = *bridge_.pending_mapping();
    if (!result->report.feasible())
      return {SolverCandidateStatus::Infeasible, std::move(mapping), std::move(result->report), std::nullopt};
    std::optional<MappingSolverObjectiveValue> value;
    if (objective != nullptr && objective->belongs_to(input_)) {
      ++counts.ace_objective_delta_calls;
      value = objective->evaluate(assignments, routes);
    }
    if (!value) {
      ++counts.ace_objective_full_calls;
      value = detail::evaluate_solver_objective_from_indices(input_, assignments, routes);
    }
    if (!value)
      return {SolverCandidateStatus::UnsupportedNumericRange, std::move(mapping), std::move(result->report), std::nullopt};
    return {SolverCandidateStatus::Feasible, std::move(mapping), std::move(result->report), std::move(value)};
  }
  bool commit() { return bridge_.commit(); }
  void rollback() { bridge_.rollback(); }
 private:
  const MappingSolverInput& input_;
  RouteBridge bridge_;
};
}
