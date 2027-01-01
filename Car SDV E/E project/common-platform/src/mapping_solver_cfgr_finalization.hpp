#pragma once

#include "ee/mapping_solver.hpp"

#include <utility>

namespace zonalsdv::ee::detail {

template <typename Clock, typename Validator>
void finalize_cfgr_result(CfgrMultiSearchResult& result,
                          const MappingSolverInput& input,
                          const std::uint64_t maximum_wall_time_ns,
                          const std::uint64_t overall_started,
                          Clock&& clock, Validator&& validator) {
  const bool has_candidate = result.candidate.has_value();
  const auto verification_started = has_candidate ? clock() : overall_started;
  if (has_candidate) {
    ++result.final_incumbent_validation_calls;
    auto report = validator(input.problem, *result.candidate->mapping);
    result.final_incumbent_validation_passed = report.feasible();
    result.final_incumbent_validation_report = report;
    if (report.feasible()) {
      result.candidate->validation = std::move(report);
    } else {
      result.candidate.reset();
      result.assignment_node_indices.clear();
      result.route_candidate_indices.clear();
      result.selected_function_group.clear();
      result.winning_conflict_graph.reset();
      result.winning_structural_adjacency.reset();
      result.winning_selected_function_group.reset();
      result.status = CfgrSearchStatus::FinalValidationFailed;
    }
  }
  const auto completed = clock();
  result.total_elapsed_ns = completed - overall_started;
  result.final_validation_elapsed_ns = has_candidate ? completed - verification_started : 0;
  result.total_time_limit_reached = result.total_elapsed_ns >= maximum_wall_time_ns;
  result.candidate_availability = !has_candidate ? CfgrCandidateAvailability::NoCandidate
      : !result.final_incumbent_validation_passed ? CfgrCandidateAvailability::FinalValidationFailed
      : result.total_time_limit_reached ? CfgrCandidateAvailability::VerifiedAfterLimit
                                       : CfgrCandidateAvailability::VerifiedWithinLimit;
}

}
