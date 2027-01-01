#include "ee/mapping_solver.hpp"

#include <algorithm>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee {
namespace {

std::size_t node_index(const MappingSolverInput& input, const std::string& id) {
  for (std::size_t index = 0; index < input.problem.nodes.size(); ++index) {
    if (input.problem.nodes[index].id == id) return index;
  }
  return input.problem.nodes.size();
}

std::size_t function_index(const MappingSolverInput& input,
                           const std::string& id) {
  for (std::size_t index = 0; index < input.problem.functions.size(); ++index) {
    if (input.problem.functions[index].id == id) return index;
  }
  return input.problem.functions.size();
}

std::vector<std::vector<std::size_t>> compatible_routes(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignments) {
  std::vector<std::vector<std::size_t>> choices;
  choices.reserve(input.problem.edges.size());
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    const auto source = function_index(input, edge.source_function_id);
    const auto destination = function_index(input, edge.destination_function_id);
    std::vector<std::size_t> matches;
    for (std::size_t route_index = 0;
         route_index < input.route_candidates[edge_index].candidates.size();
         ++route_index) {
      const auto& route = input.route_candidates[edge_index].candidates[route_index];
      if (route.source_node_index == assignments[source] &&
          route.destination_node_index == assignments[destination]) {
        matches.push_back(route_index);
      }
    }
    choices.push_back(std::move(matches));
  }
  return choices;
}

bool issue_targets_function(const MappingIssueCode code) {
  switch (code) {
    case MappingIssueCode::InvalidFunction:
    case MappingIssueCode::DuplicateFunctionId:
    case MappingIssueCode::MissingScenarioPeriod:
    case MappingIssueCode::DuplicateScenarioPeriod:
    case MappingIssueCode::MissingCpuCost:
    case MappingIssueCode::DuplicateCpuCost:
    case MappingIssueCode::MissingAssignment:
    case MappingIssueCode::DuplicateAssignment:
    case MappingIssueCode::UnknownAssignedFunction:
    case MappingIssueCode::NodeAffinityViolation:
    case MappingIssueCode::InterfaceAffinityViolation:
    case MappingIssueCode::IoZoneAffinityViolation:
    case MappingIssueCode::ExecutionCostExceedsDeadline:
    case MappingIssueCode::ColocationViolation:
    case MappingIssueCode::SeparationViolation:
    case MappingIssueCode::FailureDomainViolation:
      return true;
    default:
      return false;
  }
}

bool issue_targets_node(const MappingIssueCode code) {
  switch (code) {
    case MappingIssueCode::InvalidNode:
    case MappingIssueCode::DuplicateNodeId:
    case MappingIssueCode::UnknownAssignedNode:
    case MappingIssueCode::CpuCapacityExceeded:
    case MappingIssueCode::MemoryCapacityExceeded:
      return true;
    default:
      return false;
  }
}

bool advance(std::vector<std::size_t>& positions,
             const std::vector<std::vector<std::size_t>>& choices);

std::optional<CfgrSearchStatus> evaluate_routes(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignments,
    const std::vector<std::vector<std::size_t>>& routes,
    const CfgrSearchLimits limits, CfgrSearchResult& result,
    std::vector<MappingIssue>& feedback) {
  std::vector<std::size_t> positions(routes.size(), 0);
  bool more = true;
  while (more) {
    if (result.route_candidate_evaluations >=
        limits.maximum_route_candidate_evaluations) {
      return CfgrSearchStatus::SearchLimitReached;
    }
    std::vector<std::size_t> selected;
    selected.reserve(routes.size());
    for (std::size_t edge = 0; edge < routes.size(); ++edge) {
      selected.push_back(routes[edge][positions[edge]]);
    }
    ++result.route_candidate_evaluations;
    auto candidate = mapping_from_solver_indices(input, assignments, selected);
    if (candidate.status == SolverCandidateStatus::UnsupportedNumericRange) {
      return CfgrSearchStatus::UnsupportedNumericRange;
    }
    if (candidate.status == SolverCandidateStatus::InvalidInput ||
        candidate.status == SolverCandidateStatus::InvalidIndices) {
      return CfgrSearchStatus::InvalidInput;
    }
    if (candidate.validation.has_value()) {
      feedback.insert(feedback.end(), candidate.validation->issues.begin(),
                      candidate.validation->issues.end());
    }
    if (candidate.status == SolverCandidateStatus::Infeasible) {
      ++result.infeasible_candidates;
    } else if (candidate.status == SolverCandidateStatus::Feasible &&
               (!result.candidate.has_value() ||
                candidate.objective->numerator <
                    result.candidate->objective->numerator)) {
      result.candidate = std::move(candidate);
    }
    more = advance(positions, routes);
  }
  return std::nullopt;
}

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

bool has_empty_choice(const std::vector<std::vector<std::size_t>>& choices) {
  return std::any_of(choices.begin(), choices.end(),
                     [](const auto& choice) { return choice.empty(); });
}

}

CfgrSearchResult cfgr_conflict_guided_reallocation(
    const MappingSolverInput& input, const ScenarioAwareSearchStart& seed,
    const CfgrSearchLimits limits) {
  CfgrSearchResult result;
  const auto input_check = validate_mapping_solver_input(input);
  if (input_check.status != MappingSolverInputStatus::Ready) {
    result.status = input_check.status == MappingSolverInputStatus::UnsupportedNumericRange
                        ? CfgrSearchStatus::UnsupportedNumericRange
                        : CfgrSearchStatus::InvalidInput;
    return result;
  }
  if (seed.assignment_node_indices.size() != input.problem.functions.size() ||
      std::any_of(seed.assignment_node_indices.begin(),
                  seed.assignment_node_indices.end(), [&](const auto index) {
                    return index >= input.problem.nodes.size();
                  })) {
    result.status = CfgrSearchStatus::InvalidInput;
    return result;
  }
  if (limits.maximum_route_candidate_evaluations == 0) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    return result;
  }

  const auto seed_routes = compatible_routes(input, seed.assignment_node_indices);
  if (has_empty_choice(seed_routes)) {
    result.status = CfgrSearchStatus::NoRouteCandidate;
    ++result.assignments_without_route_candidates;
    return result;
  }
  std::vector<MappingIssue> feedback;
  const auto seed_stop = evaluate_routes(
      input, seed.assignment_node_indices, seed_routes, limits, result, feedback);
  if (seed_stop.has_value()) {
    result.status = *seed_stop;
    return result;
  }
  std::vector<std::uint64_t> function_scores(input.problem.functions.size());
  std::vector<std::uint64_t> node_scores(input.problem.nodes.size());
  for (const auto& issue : feedback) {
    if (issue_targets_function(issue.code)) {
      const auto issue_function = function_index(input, issue.subject_id);
      if (issue_function < function_scores.size()) ++function_scores[issue_function];
    }
    if (issue_targets_node(issue.code)) {
      const auto issue_node = node_index(input, issue.subject_id);
      if (issue_node < node_scores.size()) ++node_scores[issue_node];
    }
  }
  for (std::size_t function = 0; function < input.problem.functions.size(); ++function) {
    for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
      const auto& model_edge = input.problem.edges[edge];
      if (model_edge.source_function_id == input.problem.functions[function].id ||
          model_edge.destination_function_id == input.problem.functions[function].id) {
        function_scores[function] += input.route_candidates[edge].candidates.size();
      }
    }
  }
  result.function_order.resize(input.problem.functions.size());
  std::iota(result.function_order.begin(), result.function_order.end(), 0);
  std::stable_sort(result.function_order.begin(), result.function_order.end(),
                   [&](const auto left, const auto right) {
                     if (function_scores[left] != function_scores[right]) {
                       return function_scores[left] > function_scores[right];
                     }
                     return left < right;
                   });
  result.node_orders.resize(input.problem.functions.size());
  for (std::size_t function = 0; function < input.problem.functions.size(); ++function) {
    for (const auto& id : input.problem.functions[function].allowed_nodes) {
      result.node_orders[function].push_back(node_index(input, id));
    }
    std::stable_sort(result.node_orders[function].begin(),
                     result.node_orders[function].end(), [&](const auto left, const auto right) {
                       if (node_scores[left] != node_scores[right]) {
                         return node_scores[left] < node_scores[right];
                       }
                       return left < right;
                     });
  }

  bool saw_route_candidate = true;
  for (const auto function : result.function_order) {
    for (const auto node : result.node_orders[function]) {
      if (node == seed.assignment_node_indices[function]) continue;
      if (result.neighbors_examined >= limits.maximum_neighbors) {
        result.status = CfgrSearchStatus::SearchLimitReached;
        return result;
      }
      ++result.neighbors_examined;
      auto assignments = seed.assignment_node_indices;
      assignments[function] = node;
      const auto routes = compatible_routes(input, assignments);
      if (has_empty_choice(routes)) {
        ++result.assignments_without_route_candidates;
        continue;
      }
      saw_route_candidate = true;
      const auto stop = evaluate_routes(input, assignments, routes, limits, result,
                                        feedback);
      if (stop.has_value()) {
        result.status = *stop;
        return result;
      }
    }
  }
  result.status = result.candidate.has_value() &&
                          result.candidate->status == SolverCandidateStatus::Feasible
                      ? CfgrSearchStatus::CandidateFound
                  : saw_route_candidate ? CfgrSearchStatus::NoFeasibleCandidate
                                        : CfgrSearchStatus::NoRouteCandidate;
  return result;
}

}
