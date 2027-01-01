#include "mapping_solver_search_internal.hpp"

#include "mapping_solver_incremental_objective.hpp"
#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {
namespace {

bool advance_positions(std::vector<std::size_t>& positions,
                       const std::vector<std::vector<std::size_t>>& choices) {
  for (std::size_t reverse = positions.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    ++positions[index];
    if (positions[index] < choices[index].size()) return true;
    positions[index] = 0;
  }
  return false;
}

bool advance_combination(std::vector<std::size_t>& indices,
                         const std::size_t item_count) {
  for (std::size_t reverse = indices.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    const auto maximum = item_count - (indices.size() - index);
    if (indices[index] == maximum) continue;
    ++indices[index];
    for (std::size_t next = index + 1; next < indices.size(); ++next) {
      indices[next] = indices[next - 1] + 1;
    }
    return true;
  }
  return false;
}

std::vector<std::vector<std::size_t>> alternatives(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& functions) {
  std::vector<std::vector<std::size_t>> choices;
  choices.reserve(functions.size());
  for (const auto function : functions) {
    std::vector<std::size_t> nodes;
    for (const auto& node_id : input.problem.functions[function].allowed_nodes) {
      const auto node = find_id_index(input.problem.nodes, node_id);
      if (node != assignments[function]) nodes.push_back(node);
    }
    choices.push_back(std::move(nodes));
  }
  return choices;
}

bool has_empty_choice(const std::vector<std::vector<std::size_t>>& choices) {
  return std::any_of(choices.begin(), choices.end(),
                     [](const auto& choice) { return choice.empty(); });
}

}

ExactReassignmentOutcome scan_exact_reassignments(
    ExactReassignmentScan scan) {
  ExactReassignmentOutcome outcome;
  if (scan.maximum_combinations == 0 ||
      scan.assignments.size() < scan.changed_function_count) {
    return outcome;
  }
  std::vector<std::size_t> functions(scan.changed_function_count);
  for (std::size_t index = 0; index < functions.size(); ++index) {
    functions[index] = index;
  }
  bool more_function_sets = true;
  while (more_function_sets) {
    if (observe_search_deadline(scan.deadline, scan.result)) {
      outcome.stopped = ScenarioAwareSearchStatus::WallTimeLimitReached;
      return outcome;
    }
    const auto choices = alternatives(scan.input, scan.assignments, functions);
    if (!has_empty_choice(choices)) {
      std::vector<std::size_t> positions(scan.changed_function_count, 0);
      bool more_choices = true;
      while (more_choices) {
        if (observe_search_deadline(scan.deadline, scan.result)) {
          outcome.stopped = ScenarioAwareSearchStatus::WallTimeLimitReached;
          return outcome;
        }
        if (scan.counters.budget_combinations_examined >=
            scan.maximum_combinations) {
          outcome.stopped = ScenarioAwareSearchStatus::SearchLimitReached;
          return outcome;
        }
        ++scan.counters.budget_combinations_examined;
        ++scan.counters.result_combinations_examined;
        if (scan.counters.profile_combinations_examined != nullptr) {
          ++*scan.counters.profile_combinations_examined;
        }
        auto neighbor = scan.assignments;
        for (std::size_t index = 0; index < functions.size(); ++index) {
          neighbor[functions[index]] = choices[index][positions[index]];
        }
        const auto evaluations_before = scan.result.candidate_evaluations;
        auto evaluation = evaluate_search_assignment(
            scan.input, neighbor, scan.limits, scan.deadline, scan.result,
            scan.objective_state);
        if (scan.counters.profile_candidate_evaluations != nullptr) {
          *scan.counters.profile_candidate_evaluations +=
              scan.result.candidate_evaluations - evaluations_before;
        }
        if (evaluation.status != SearchEvaluationStatus::Complete) {
          outcome.stopped = map_search_evaluation_status(evaluation.status);
          return outcome;
        }
        if (evaluation.best.has_value() &&
            evaluation.best->candidate.objective->numerator <
                scan.incumbent.candidate.objective->numerator &&
            (!outcome.best.has_value() ||
             evaluation.best->candidate.objective->numerator <
                 outcome.best->candidate.objective->numerator)) {
          outcome.best = std::move(evaluation.best);
        }
        more_choices = advance_positions(positions, choices);
      }
    }
    more_function_sets =
        advance_combination(functions, scan.assignments.size());
  }
  return outcome;
}

}
