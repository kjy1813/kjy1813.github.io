#include "mapping_validator_internal.hpp"

namespace zonalsdv::ee {

namespace {
MappingValidationReport validate_after_model(detail::ValidationContext& context) {
  detail::validate_mapping_shape(context);
  if (!context.mapping_issues.empty()) {
    return {MappingValidationStatus::InvalidMapping,
            std::move(context.mapping_issues)};
  }

  detail::validate_feasibility(context);
  if (!context.feasibility_issues.empty()) {
    return {MappingValidationStatus::InfeasibleMapping,
            std::move(context.feasibility_issues)};
  }
  return {MappingValidationStatus::Feasible, {}};
}

}

MappingValidationReport validate_mapping(const MappingProblem& problem,
                                         const FunctionMapping& mapping) {
  detail::ValidationContext context(problem, mapping);
  detail::validate_model(context);
  if (!context.model_issues.empty()) {
    return {MappingValidationStatus::InvalidModel,
            std::move(context.model_issues)};
  }
  return validate_after_model(context);
}

MappingValidationReport detail::validate_mapping_with_valid_model(
    const MappingProblem& problem, const FunctionMapping& mapping) {
  ValidationContext context(problem, mapping);
  return validate_after_model(context);
}

}
