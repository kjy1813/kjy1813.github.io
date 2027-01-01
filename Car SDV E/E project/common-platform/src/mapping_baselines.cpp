#include "mapping_baseline_internal.hpp"

#include <utility>

namespace zonalsdv::ee {

MappingCandidateResult manual_mapping_candidate(const MappingProblem& problem,
                                                const FunctionMapping& mapping) {
  auto evaluation = evaluate_mapping_cost(problem, mapping);
  if (evaluation.validation.status == MappingValidationStatus::InvalidModel) {
    return detail::invalid_problem_result(std::move(evaluation.validation));
  }
  if (!evaluation.validation.feasible()) {
    MappingCandidateResult result;
    result.status = MappingCandidateStatus::InvalidManualCandidate;
    result.validation = std::move(evaluation.validation);
    return result;
  }
  MappingCandidateResult result;
  result.status = MappingCandidateStatus::CandidateFound;
  result.mapping = mapping;
  result.cost = evaluation.cost;
  result.validation = std::move(evaluation.validation);
  return result;
}

}
