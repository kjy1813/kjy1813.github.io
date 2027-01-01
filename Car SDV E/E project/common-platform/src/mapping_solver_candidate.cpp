#include "mapping_solver_internal.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_cfgr_cpu_dependency.hpp"
#include "mapping_cost_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <chrono>

namespace zonalsdv::ee {

namespace {

SolverCandidateResult make_candidate(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices,
    ScenarioAwareSearchProfile* const profile,
    detail::IncrementalObjectiveState* const objective_state,
    const MappingSolverInputValidation* const validated_input = nullptr,
    std::uint64_t* const validation_calls = nullptr,
    const bool partial_validation = false,
    std::uint64_t* const partial_calls = nullptr,
    std::uint64_t* const final_verification_calls = nullptr,
    const MappingValidationReport* const dependency_report = nullptr) {
  const auto input_check = validated_input == nullptr
                               ? validate_mapping_solver_input(input)
                               : *validated_input;
  if (input_check.status != MappingSolverInputStatus::Ready) {
    return {input_check.status ==
                    MappingSolverInputStatus::UnsupportedNumericRange
                ? SolverCandidateStatus::UnsupportedNumericRange
                : SolverCandidateStatus::InvalidInput,
            std::nullopt, std::nullopt, std::nullopt};
  }
  if (assignment_node_indices.size() != input.problem.functions.size() ||
      route_candidate_indices.size() != input.problem.edges.size()) {
    return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt,
            std::nullopt};
  }

  FunctionMapping mapping;
  for (std::size_t function_index = 0;
       function_index < input.problem.functions.size(); ++function_index) {
    const auto node_index = assignment_node_indices[function_index];
    if (node_index >= input.problem.nodes.size()) {
      return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt,
              std::nullopt};
    }
    mapping.assignments.push_back({input.problem.functions[function_index].id,
                                   input.problem.nodes[node_index].id});
  }
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto candidate_index = route_candidate_indices[edge_index];
    const auto& candidates = input.route_candidates[edge_index].candidates;
    if (candidate_index >= candidates.size()) {
      return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt,
              std::nullopt};
    }
    const auto& edge = input.problem.edges[edge_index];
    const auto source_function = detail::find_id_index(
        input.problem.functions, edge.source_function_id);
    const auto destination_function = detail::find_id_index(
        input.problem.functions, edge.destination_function_id);
    const auto& candidate = candidates[candidate_index];
    if (assignment_node_indices[source_function] !=
            candidate.source_node_index ||
        assignment_node_indices[destination_function] !=
            candidate.destination_node_index) {
      return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt,
              std::nullopt};
    }
    mapping.routes.push_back({edge.id, candidate.link_ids});
  }

  auto started = std::chrono::steady_clock::time_point{};
  if (profile != nullptr) {
    ++profile->validator_calls;
    started = std::chrono::steady_clock::now();
  }
  MappingValidationReport validation;
  if (dependency_report != nullptr) {
    validation = *dependency_report;
    if (validation.feasible()) {
      if (validation_calls != nullptr) ++*validation_calls;
      if (final_verification_calls != nullptr) ++*final_verification_calls;
      validation = validate_mapping(input.problem, mapping);
    }
  } else if (partial_validation) {
    if (partial_calls != nullptr) ++*partial_calls;
    validation = detail::validate_mapping_with_valid_model(input.problem, mapping);
    if (validation.feasible()) {
      if (validation_calls != nullptr) ++*validation_calls;
      if (final_verification_calls != nullptr) ++*final_verification_calls;
      validation = validate_mapping(input.problem, mapping);
    }
  } else {
    if (validation_calls != nullptr) ++*validation_calls;
    validation = validate_mapping(input.problem, mapping);
  }
  if (profile != nullptr) {
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - started);
    detail::saturating_add(profile->validator_elapsed_ns,
                           static_cast<std::uint64_t>(elapsed.count()));
    detail::saturating_add(profile->candidate_evaluation_elapsed_ns,
                           static_cast<std::uint64_t>(elapsed.count()));
  }
  if (!validation.feasible()) {
    return {SolverCandidateStatus::Infeasible, std::move(mapping),
            std::move(validation), std::nullopt};
  }
  if (profile != nullptr) {
    ++profile->objective_calls;
    started = std::chrono::steady_clock::now();
  }
  auto objective = objective_state == nullptr
                       ? detail::evaluate_solver_objective_from_indices(
                             input, assignment_node_indices,
                             route_candidate_indices)
                       : objective_state->evaluate(assignment_node_indices,
                                                   route_candidate_indices);
  if (profile != nullptr) {
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now() - started);
    detail::saturating_add(profile->objective_elapsed_ns,
                           static_cast<std::uint64_t>(elapsed.count()));
    detail::saturating_add(profile->candidate_evaluation_elapsed_ns,
                           static_cast<std::uint64_t>(elapsed.count()));
  }
  if (!objective.has_value()) {
    return {SolverCandidateStatus::UnsupportedNumericRange, std::move(mapping),
            std::move(validation), std::nullopt};
  }
  return {SolverCandidateStatus::Feasible, std::move(mapping),
          std::move(validation), std::move(objective)};
}

}

detail::ValidatedSolverInputSnapshot::ValidatedSolverInputSnapshot(
    const MappingSolverInput& input)
    : input_(input), validation_(validate_mapping_solver_input(input_)) {}

SolverCandidateResult detail::ValidatedSolverInputSnapshot::candidate(
    const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes,
    IncrementalObjectiveState* const objective_state,
    std::uint64_t* const validation_calls, const bool reuse_input_validation,
    const bool partial_validation, std::uint64_t* const partial_calls,
    std::uint64_t* const final_verification_calls) const {
  return make_candidate(input_, assignments, routes, nullptr,
                        objective_state != nullptr && objective_state->belongs_to(input_)
                            ? objective_state : nullptr,
                        reuse_input_validation ? &validation_ : nullptr, validation_calls,
                        partial_validation && validation_.status == MappingSolverInputStatus::Ready,
                        partial_calls, final_verification_calls);
}

SolverCandidateResult detail::ValidatedSolverInputSnapshot::candidate_with_cpu_dependency(
    const std::vector<std::size_t>& assignments, const std::vector<std::size_t>& routes,
    IncrementalObjectiveState* const objective_state, const CfgrCpuDependencyState* const state,
    const bool reuse_input_validation, std::uint64_t& validation_calls,
    std::uint64_t& dependency_calls, std::uint64_t& final_verification_calls) const {
  const auto report = state != nullptr && state->belongs_to(input_)
      ? state->evaluate(assignments, routes) : std::nullopt;
  if (report.has_value()) ++dependency_calls;
  return make_candidate(input_, assignments, routes, nullptr,
      objective_state != nullptr && objective_state->belongs_to(input_) ? objective_state : nullptr,
      reuse_input_validation ? &validation_ : nullptr, &validation_calls, false,
      nullptr, &final_verification_calls, report.has_value() ? &*report : nullptr);
}

SolverCandidateResult detail::mapping_from_solver_indices_counted(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes, IncrementalObjectiveState* const objective_state,
    std::uint64_t& validation_calls) {
  return make_candidate(input, assignments, routes, nullptr, objective_state, nullptr,
                        &validation_calls);
}

SolverCandidateResult mapping_from_solver_indices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices) {
  return make_candidate(input, assignment_node_indices, route_candidate_indices,
                        nullptr, nullptr);
}

SolverCandidateResult detail::mapping_from_solver_indices_profiled(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices,
    ScenarioAwareSearchProfile& profile) {
  return make_candidate(input, assignment_node_indices, route_candidate_indices,
                        &profile, nullptr);
}

SolverCandidateResult detail::mapping_from_solver_indices_incremental_profiled(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices,
    IncrementalObjectiveState& objective_state,
    ScenarioAwareSearchProfile* const profile) {
  return make_candidate(input, assignment_node_indices, route_candidate_indices,
                        profile, &objective_state);
}

}
