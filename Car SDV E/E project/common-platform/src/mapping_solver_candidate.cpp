#include "mapping_solver_internal.hpp"
#include "mapping_solver_incremental_objective.hpp"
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
    detail::IncrementalObjectiveState* const objective_state) {
  const auto input_check = validate_mapping_solver_input(input);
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
  auto validation = validate_mapping(input.problem, mapping);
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
