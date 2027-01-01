#include "mapping_solver_search_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

bool advance(std::vector<std::size_t>& positions,
             const std::vector<std::vector<std::size_t>>& choices) {
  for (std::size_t reverse = positions.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    ++positions[index];
    if (positions[index] < choices[index].size()) return true;
    positions[index] = 0;
  }
  return false;
}

std::vector<std::vector<std::size_t>> suffix_choices(
    const MappingSolverInput& input, const std::size_t first_suffix_function) {
  std::vector<std::vector<std::size_t>> choices;
  for (std::size_t function_index = first_suffix_function;
       function_index < input.problem.functions.size(); ++function_index) {
    std::vector<std::size_t> nodes;
    for (const auto& node_id :
         input.problem.functions[function_index].allowed_nodes) {
      nodes.push_back(find_id_index(input.problem.nodes, node_id));
    }
    choices.push_back(std::move(nodes));
  }
  return choices;
}

SearchAssignmentEvaluation evaluate_repaired_rollouts(
    const MappingSolverInput& input, std::vector<std::size_t> assignments,
    const std::size_t first_suffix_function,
    const ScenarioAwareSearchLimits limits, SearchDeadline& deadline,
    ScenarioAwareSearchResult& result) {
  const auto choices = suffix_choices(input, first_suffix_function);
  std::vector<std::size_t> positions(choices.size(), 0);
  bool more = true;
  while (more) {
    for (std::size_t choice_index = 0; choice_index < choices.size();
         ++choice_index) {
      assignments[first_suffix_function + choice_index] =
          choices[choice_index][positions[choice_index]];
    }
    const auto evaluations_before = result.candidate_evaluations;
    auto evaluation = evaluate_search_assignment(input, assignments, limits,
                                                 deadline, result);
    if (evaluation.status != SearchEvaluationStatus::Complete ||
        evaluation.best.has_value()) {
      return evaluation;
    }
    if (result.candidate_evaluations == evaluations_before &&
        observe_search_deadline(deadline, result)) {
      return {SearchEvaluationStatus::WallTimeLimitReached, std::nullopt};
    }
    more = !choices.empty() && advance(positions, choices);
  }
  return {};
}

}

SearchAssignmentEvaluation construct_search_candidate(
    const MappingSolverInput& input, const ScenarioAwareSearchLimits limits,
    SearchDeadline& deadline, ScenarioAwareSearchResult& result) {
  std::vector<std::size_t> assignments;
  for (const auto& function : input.problem.functions) {
    assignments.push_back(
        find_id_index(input.problem.nodes, function.allowed_nodes[0]));
  }

  std::optional<SearchCandidate> incumbent;
  for (std::size_t function_index = 0;
       function_index < input.problem.functions.size(); ++function_index) {
    std::optional<SearchCandidate> best_rollout;
    for (const auto& node_id :
         input.problem.functions[function_index].allowed_nodes) {
      assignments[function_index] = find_id_index(input.problem.nodes, node_id);
      auto evaluation = evaluate_repaired_rollouts(
          input, assignments, function_index + 1, limits, deadline, result);
      if (evaluation.status != SearchEvaluationStatus::Complete) {
        if (evaluation.best.has_value() &&
            (!best_rollout.has_value() ||
             evaluation.best->candidate.objective->numerator <
                 best_rollout->candidate.objective->numerator)) {
          best_rollout = std::move(evaluation.best);
        }
        return {evaluation.status, std::move(best_rollout)};
      }
      if (evaluation.best.has_value() &&
          (!best_rollout.has_value() ||
           evaluation.best->candidate.objective->numerator <
               best_rollout->candidate.objective->numerator)) {
        best_rollout = std::move(evaluation.best);
      }
    }
    if (!best_rollout.has_value()) return {};
    assignments = best_rollout->assignments;
    incumbent = std::move(best_rollout);
  }
  return {SearchEvaluationStatus::Complete, std::move(incumbent)};
}

}
