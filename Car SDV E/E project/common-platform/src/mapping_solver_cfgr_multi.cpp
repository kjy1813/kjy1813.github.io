#include "ee/mapping_solver.hpp"

#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_cfgr_cache.hpp"
#include "mapping_solver_cfgr_cpu_dependency.hpp"
#include "mapping_solver_cfgr_finalization.hpp"
#include "mapping_solver_internal.hpp"
#include "mapping_solver_search_internal.hpp"
#include "mapping_cost_internal.hpp"
#include "../dev03-ace/cfgr_adapter.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>
#include <optional>
#include <utility>

namespace zonalsdv::ee {
namespace {

std::uint64_t elapsed_since(const std::chrono::steady_clock::time_point started) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now() - started).count());
}

class CacheLifecycle {
 public:
  explicit CacheLifecycle(const std::size_t capacity) {
    if (capacity == 0) return;
    const auto started = std::chrono::steady_clock::now();
    cache_.emplace(capacity);
    create_elapsed_ns_ = elapsed_since(started);
  }

  detail::CfgrCandidateCache* get() { return cache_.has_value() ? &*cache_ : nullptr; }

  void finish(CfgrMultiSearchResult& result) {
    if (!cache_.has_value()) return;
    result.candidate_cache_create_calls = 1;
    result.candidate_cache_create_elapsed_ns = create_elapsed_ns_;
    result.candidate_cache_destroyed_entries = cache_->size();
    ++result.candidate_cache_destroy_calls;
    const auto started = std::chrono::steady_clock::now();
    cache_.reset();
    result.candidate_cache_destroy_elapsed_ns = elapsed_since(started);
    const auto payload_elements = static_cast<std::uint64_t>(result.candidate_cache_peak_key_index_elements);
    if (!detail::checked_multiply(payload_elements, 2 * sizeof(std::size_t),
                                  result.candidate_cache_peak_key_index_payload_bytes)) {
      result.candidate_cache_peak_key_index_payload_bytes = std::numeric_limits<std::uint64_t>::max();
    }
  }

 private:
  std::optional<detail::CfgrCandidateCache> cache_;
  std::uint64_t create_elapsed_ns_{};
};

template <typename T>
std::size_t index_of(const std::vector<T>& values, const std::string& id) {
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (values[index].id == id) return index;
  }
  return values.size();
}

std::vector<std::vector<std::size_t>> routes_for(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment,
    const std::vector<std::pair<std::size_t, std::size_t>>& endpoints) {
  std::vector<std::vector<std::size_t>> choices;
  choices.reserve(input.problem.edges.size());
  for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
    const auto [source, destination] = endpoints[edge];
    std::vector<std::size_t> matches;
    for (std::size_t route = 0; route < input.route_candidates[edge].candidates.size(); ++route) {
      const auto& candidate = input.route_candidates[edge].candidates[route];
      if (candidate.source_node_index == assignment[source] &&
          candidate.destination_node_index == assignment[destination]) matches.push_back(route);
    }
    choices.push_back(std::move(matches));
  }
  return choices;
}

bool advance(std::vector<std::size_t>& positions,
             const std::vector<std::vector<std::size_t>>& choices) {
  for (std::size_t reverse = positions.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    if (++positions[index] < choices[index].size()) return true;
    positions[index] = 0;
  }
  return false;
}

bool empty_choice(const std::vector<std::vector<std::size_t>>& choices) {
  return std::any_of(choices.begin(), choices.end(),
                     [](const auto& choice) { return choice.empty(); });
}

struct ValidationFeedback {
  MappingIssue issue;
  std::vector<std::size_t> assignment;
  std::vector<std::size_t> routes;
};

void add_edge(std::vector<CfgrConflictEdge>& graph, std::size_t first,
              std::size_t second, CfgrConflictKind kind,
              std::optional<MappingIssueCode> issue, std::string resource) {
  if (first == second) return;
  if (first > second) std::swap(first, second);
  graph.push_back({first, second, kind, issue, std::move(resource)});
}

void sort_graph(std::vector<CfgrConflictEdge>& graph) {
  std::stable_sort(graph.begin(), graph.end(), [](const auto& left, const auto& right) {
    if (left.first_function_index != right.first_function_index)
      return left.first_function_index < right.first_function_index;
    if (left.second_function_index != right.second_function_index)
      return left.second_function_index < right.second_function_index;
    if (left.kind != right.kind) return left.kind < right.kind;
    return left.resource_id < right.resource_id;
  });
}

std::vector<CfgrConflictEdge> make_graph(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment,
    const std::vector<ValidationFeedback>& feedback,
    std::vector<CfgrConflictEdge>& structural_adjacency,
    const CfgrConflictGuidance guidance) {
  std::vector<CfgrConflictEdge> graph;
  if (guidance == CfgrConflictGuidance::StructuralOnly ||
      guidance == CfgrConflictGuidance::ValidationAndStructural) {
    for (std::size_t first = 0; first < assignment.size(); ++first) {
      for (std::size_t second = first + 1; second < assignment.size(); ++second) {
        if (assignment[first] == assignment[second]) {
          add_edge(structural_adjacency, first, second,
                   CfgrConflictKind::SharedNodeResource, std::nullopt,
                   input.problem.nodes[assignment[first]].id);
        }
      }
    }
    for (const auto& edge : input.problem.edges) {
      const auto first = index_of(input.problem.functions, edge.source_function_id);
      const auto second = index_of(input.problem.functions, edge.destination_function_id);
      if (first < assignment.size() && second < assignment.size()) {
        add_edge(structural_adjacency, first, second, CfgrConflictKind::RouteCoupling,
                 std::nullopt, edge.id);
      }
    }
  }
  const auto add_participants = [&](const MappingIssue& issue,
                                    const std::vector<std::size_t>& participants) {
    for (std::size_t first = 0; first < participants.size(); ++first) {
      for (std::size_t second = first + 1; second < participants.size(); ++second) {
        add_edge(graph, participants[first], participants[second],
                 CfgrConflictKind::ValidationIssue, issue.code, issue.subject_id);
      }
    }
  };
  if (guidance == CfgrConflictGuidance::ValidationOnly ||
      guidance == CfgrConflictGuidance::ValidationAndStructural) {
    for (const auto& entry : feedback) {
    const auto& issue = entry.issue;
    const auto& issue_assignment = entry.assignment;
    std::vector<std::size_t> participants;
    const auto function_issue = [&] {
      return issue.code == MappingIssueCode::InvalidFunction ||
             issue.code == MappingIssueCode::DuplicateFunctionId ||
             issue.code == MappingIssueCode::MissingScenarioPeriod ||
             issue.code == MappingIssueCode::DuplicateScenarioPeriod ||
             issue.code == MappingIssueCode::MissingCpuCost ||
             issue.code == MappingIssueCode::DuplicateCpuCost ||
             issue.code == MappingIssueCode::MissingAssignment ||
             issue.code == MappingIssueCode::DuplicateAssignment ||
             issue.code == MappingIssueCode::UnknownAssignedFunction ||
             issue.code == MappingIssueCode::NodeAffinityViolation ||
             issue.code == MappingIssueCode::InterfaceAffinityViolation ||
             issue.code == MappingIssueCode::IoZoneAffinityViolation ||
             issue.code == MappingIssueCode::ExecutionCostExceedsDeadline ||
             issue.code == MappingIssueCode::ColocationViolation ||
             issue.code == MappingIssueCode::SeparationViolation ||
             issue.code == MappingIssueCode::FailureDomainViolation;
    }();
    if (function_issue) {
      const auto function = index_of(input.problem.functions, issue.subject_id);
      if (function < assignment.size()) participants.push_back(function);
      for (const auto& relation : input.problem.relations) {
        if (std::find(relation.function_ids.begin(), relation.function_ids.end(),
                      issue.subject_id) == relation.function_ids.end()) continue;
        for (const auto& member : relation.function_ids) {
          const auto index = index_of(input.problem.functions, member);
          if (index < assignment.size()) participants.push_back(index);
        }
      }
    } else if (issue.code == MappingIssueCode::CpuCapacityExceeded ||
               issue.code == MappingIssueCode::MemoryCapacityExceeded ||
               issue.code == MappingIssueCode::UnknownAssignedNode) {
      const auto node = index_of(input.problem.nodes, issue.subject_id);
      if (node < input.problem.nodes.size()) {
        for (std::size_t function = 0; function < issue_assignment.size(); ++function)
          if (issue_assignment[function] == node) participants.push_back(function);
      }
    } else if (issue.code == MappingIssueCode::LinkBandwidthExceeded ||
               issue.code == MappingIssueCode::UnknownRouteLink) {
      for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
        if (edge >= input.route_candidates.size()) continue;
        const auto source = index_of(input.problem.functions,
                                     input.problem.edges[edge].source_function_id);
        const auto destination = index_of(input.problem.functions,
                                          input.problem.edges[edge].destination_function_id);
        if (edge >= entry.routes.size() ||
            entry.routes[edge] >= input.route_candidates[edge].candidates.size()) continue;
        const auto& route = input.route_candidates[edge].candidates[entry.routes[edge]];
        {
          if (std::find(route.link_ids.begin(), route.link_ids.end(), issue.subject_id) !=
              route.link_ids.end()) {
            if (source < assignment.size()) participants.push_back(source);
            if (destination < assignment.size()) participants.push_back(destination);
          }
        }
      }
    } else if (issue.code == MappingIssueCode::RouteEndpointMismatch ||
               issue.code == MappingIssueCode::RouteDiscontinuity ||
               issue.code == MappingIssueCode::MissingRoute) {
      for (const auto& edge : input.problem.edges) {
        if (edge.id != issue.subject_id) continue;
        const auto source = index_of(input.problem.functions, edge.source_function_id);
        const auto destination = index_of(input.problem.functions, edge.destination_function_id);
        if (source < assignment.size()) participants.push_back(source);
        if (destination < assignment.size()) participants.push_back(destination);
      }
    }
    std::sort(participants.begin(), participants.end());
    participants.erase(std::unique(participants.begin(), participants.end()), participants.end());
      add_participants(issue, participants);
    }
  }
  sort_graph(graph);
  graph.erase(std::unique(graph.begin(), graph.end(), [](const auto& left, const auto& right) {
    return left.first_function_index == right.first_function_index &&
           left.second_function_index == right.second_function_index &&
           left.kind == right.kind && left.issue_code == right.issue_code &&
           left.resource_id == right.resource_id;
  }), graph.end());
  sort_graph(structural_adjacency);
  structural_adjacency.erase(std::unique(structural_adjacency.begin(), structural_adjacency.end(),
      [](const auto& left, const auto& right) {
        return left.first_function_index == right.first_function_index &&
               left.second_function_index == right.second_function_index &&
               left.kind == right.kind && left.resource_id == right.resource_id;
      }), structural_adjacency.end());
  return graph;
}

std::optional<CfgrSearchStatus> fatal_status(const SolverCandidateStatus status) {
  if (status == SolverCandidateStatus::UnsupportedNumericRange)
    return CfgrSearchStatus::UnsupportedNumericRange;
  if (status == SolverCandidateStatus::InvalidInput ||
      status == SolverCandidateStatus::InvalidIndices)
    return CfgrSearchStatus::InvalidInput;
  return std::nullopt;
}

std::uint64_t wall_clock_now_ns(const CfgrMultiSearchLimits& limits) {
  if (limits.wall_clock_ns) return limits.wall_clock_ns();
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count());
}

void next_combination(std::vector<std::size_t>& combination, std::size_t count,
                      bool& more) {
  for (std::size_t reverse = combination.size(); reverse > 0; --reverse) {
    const auto index = reverse - 1;
    const auto maximum = count - combination.size() + index;
    if (combination[index] >= maximum) continue;
    ++combination[index];
    for (std::size_t next = index + 1; next < combination.size(); ++next)
      combination[next] = combination[next - 1] + 1;
    return;
  }
  more = false;
}

}

static CfgrMultiSearchResult run_cfgr_multi_pass(
    const MappingSolverInput& source_input, const ScenarioAwareSearchStart& seed,
    const CfgrMultiSearchLimits& limits, detail::CfgrCandidateCache* const cache) {
  CfgrMultiSearchResult result;
  const auto clock_now = [&] { return wall_clock_now_ns(limits); };
  const auto started = clock_now();
  const auto observe_wall = [&] {
    result.wall_elapsed_ns = clock_now() - started;
    if (result.wall_elapsed_ns >= limits.maximum_wall_time_ns) {
      result.wall_time_limit_reached = true;
      result.status = CfgrSearchStatus::SearchLimitReached;
      return true;
    }
    return false;
  };
  if (observe_wall()) return result;
  const std::optional<MappingSolverInput> pass_owned = cache != nullptr
      ? std::optional<MappingSolverInput>{source_input} : std::nullopt;
  const auto& stable_input = pass_owned.has_value() ? *pass_owned : source_input;
  std::optional<detail::ValidatedSolverInputSnapshot> snapshot;
  if (limits.input_validation_reuse_enabled || limits.adaptive_partial_validation_enabled ||
      limits.dependency_partial_validation_enabled)
    snapshot.emplace(stable_input);
  const auto& input = snapshot.has_value() ? snapshot->input() : stable_input;
  const auto input_check = snapshot.has_value()
                               ? snapshot->validation()
                               : validate_mapping_solver_input(input);
  ++result.solver_input_validation_calls;
  if (input_check.status != MappingSolverInputStatus::Ready) {
    result.status = input_check.status == MappingSolverInputStatus::UnsupportedNumericRange
                        ? CfgrSearchStatus::UnsupportedNumericRange
                        : CfgrSearchStatus::InvalidInput;
    return result;
  }
  std::optional<dev03::CfgrAdapter> ace;
  if (limits.ace_validation_enabled && cache == nullptr &&
      !limits.adaptive_partial_validation_enabled && !limits.dependency_partial_validation_enabled) {
    ace.emplace(input, dev03::RouteOptions{true, limits.ace_adaptive_enabled, limits.ace_fusion_enabled,
        {limits.ace_nonlink_cpu, limits.ace_nonlink_memory, limits.ace_nonlink_affinity,
         limits.ace_nonlink_relations, limits.ace_nonlink_deadline}});
    ++result.ace_initializations;
    ++result.solver_input_validation_calls;
  } else if (limits.ace_validation_enabled) {
    ++result.ace_unavailable_passes;
  }
  const auto model_work = input.problem.functions.size() + input.problem.nodes.size() +
      input.problem.edges.size() + input.problem.links.size() +
      input.problem.scenarios.size() + input.problem.relations.size();
  const bool partial_selected = limits.adaptive_partial_validation_enabled &&
      model_work > 8 && limits.maximum_route_candidate_evaluations >= 3;
  const auto cpu_state = limits.dependency_partial_validation_enabled
      ? detail::CfgrCpuDependencyState::create(input, seed.assignment_node_indices,
                                               limits.maximum_route_candidate_evaluations)
      : std::nullopt;
  const auto evaluate = [&](const std::vector<std::size_t>& assignments,
                            const std::vector<std::size_t>& routes,
                            detail::IncrementalObjectiveState* objective_state) {
    detail::CfgrCandidateKey key;
    if (cache != nullptr) {
      const auto lookup_started = std::chrono::steady_clock::now();
      key = {assignments, routes};
      ++result.candidate_cache_lookups;
      const auto* found = cache->find(key);
      detail::saturating_add(result.candidate_cache_lookup_elapsed_ns,
          static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - lookup_started).count()));
      if (found != nullptr) {
        ++result.candidate_cache_hits;
        if (limits.candidate_observer) limits.candidate_observer(*found);
        return *found;
      }
      ++result.candidate_cache_misses;
    }
    if (limits.input_validation_reuse_enabled || ace.has_value()) ++result.solver_input_validation_reuses;
    else ++result.solver_input_validation_calls;
    if (limits.adaptive_partial_validation_enabled && !partial_selected &&
        !limits.dependency_partial_validation_enabled)
      ++result.partial_validation_fallbacks;
    const auto before_dependency = result.dependency_partial_validation_calls;
    auto candidate = ace.has_value()
        ? ace->evaluate(assignments, routes, objective_state, result)
        : limits.dependency_partial_validation_enabled
        ? snapshot->candidate_with_cpu_dependency(
              assignments, routes, objective_state, cpu_state.has_value() ? &*cpu_state : nullptr,
              limits.input_validation_reuse_enabled, result.candidate_mapping_validation_calls,
              result.dependency_partial_validation_calls, result.partial_final_verification_calls)
        : snapshot.has_value()
        ? snapshot->candidate(assignments, routes, objective_state,
                              &result.candidate_mapping_validation_calls,
                              limits.input_validation_reuse_enabled, partial_selected,
                              &result.partial_validation_calls,
                              &result.partial_final_verification_calls)
        : detail::mapping_from_solver_indices_counted(
              input, assignments, routes, objective_state,
              result.candidate_mapping_validation_calls);
    if (limits.dependency_partial_validation_enabled &&
        before_dependency == result.dependency_partial_validation_calls)
      ++result.dependency_partial_fallbacks;
    if (cache != nullptr) {
      const auto insert_started = std::chrono::steady_clock::now();
      if (cache->full()) {
        const auto eviction_started = std::chrono::steady_clock::now();
        cache->evict_oldest();
        detail::saturating_add(result.candidate_cache_eviction_elapsed_ns,
                               elapsed_since(eviction_started));
        ++result.candidate_cache_evictions;
      }
      const auto insert_only_started = std::chrono::steady_clock::now();
      static_cast<void>(cache->insert(std::move(key), candidate));
      detail::saturating_add(result.candidate_cache_insert_only_elapsed_ns,
                             elapsed_since(insert_only_started));
      detail::saturating_add(result.candidate_cache_insert_elapsed_ns,
          static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - insert_started).count()));
      ++result.candidate_cache_inserts;
      result.candidate_cache_peak_entries = cache->peak_entries();
      result.candidate_cache_peak_key_index_elements = cache->peak_payload_indices();
    }
    if (limits.candidate_observer) limits.candidate_observer(candidate);
    return candidate;
  };
  if (seed.assignment_node_indices.size() != input.problem.functions.size() ||
       limits.maximum_group_size == 0 || limits.maximum_assignment_candidates == 0 ||
      limits.maximum_route_candidate_evaluations == 0 ||
      std::any_of(seed.assignment_node_indices.begin(), seed.assignment_node_indices.end(),
                  [&](const auto node) { return node >= input.problem.nodes.size(); })) {
    result.status = limits.maximum_assignment_candidates == 0 ||
                            limits.maximum_route_candidate_evaluations == 0
                        ? CfgrSearchStatus::SearchLimitReached
                        : CfgrSearchStatus::InvalidInput;
    return result;
  }

  std::vector<std::pair<std::size_t, std::size_t>> endpoints;
  endpoints.reserve(input.problem.edges.size());
  for (const auto& edge : input.problem.edges) {
    endpoints.emplace_back(index_of(input.problem.functions, edge.source_function_id),
                           index_of(input.problem.functions, edge.destination_function_id));
  }

  std::vector<ValidationFeedback> feedback;
  std::vector<std::size_t> seed_routes;
  std::vector<std::size_t> best_seed_routes;
  const auto record_initialization_elapsed = [&] {
    result.initialization_elapsed_ns = clock_now() - started;
  };
  const auto seed_choices = routes_for(input, seed.assignment_node_indices, endpoints);
  if (result.assignment_candidates_examined >= limits.maximum_assignment_candidates) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    return result;
  }
  ++result.assignment_candidates_examined;
  ++result.initialization_assignment_candidates;
  std::vector<std::size_t> positions(seed_choices.size());
  bool more_routes = !empty_choice(seed_choices);
  bool saw_route_candidate = more_routes;
  while (more_routes) {
    if (observe_wall()) {
      record_initialization_elapsed();
      return result;
    }
    if (result.route_candidate_evaluations >= limits.maximum_route_candidate_evaluations) {
      record_initialization_elapsed();
      result.status = CfgrSearchStatus::SearchLimitReached;
      return result;
    }
    seed_routes.clear();
    for (std::size_t edge = 0; edge < positions.size(); ++edge)
      seed_routes.push_back(seed_choices[edge][positions[edge]]);
    ++result.route_candidate_evaluations;
    ++result.initialization_route_candidate_evaluations;
    auto candidate = evaluate(seed.assignment_node_indices, seed_routes, nullptr);
    if (const auto fatal = fatal_status(candidate.status); fatal.has_value()) {
      if (ace) { ace->rollback(); ++result.ace_rollbacks; }
      record_initialization_elapsed();
      result.status = *fatal;
      return result;
    }
    if (candidate.validation.has_value()) {
      for (const auto& issue : candidate.validation->issues)
        feedback.push_back({issue, seed.assignment_node_indices, seed_routes});
    }
    if (candidate.status == SolverCandidateStatus::Infeasible) ++result.infeasible_candidates;
    if (candidate.status == SolverCandidateStatus::Feasible &&
        (!result.candidate.has_value() || candidate.objective->numerator <
         result.candidate->objective->numerator)) {
      result.candidate = std::move(candidate);
      best_seed_routes = seed_routes;
      result.assignment_node_indices = seed.assignment_node_indices;
      result.route_candidate_indices = seed_routes;
      if (ace && ace->commit()) ++result.ace_selections;
    } else if (ace) {
      ace->rollback();
      ++result.ace_rollbacks;
    }
    more_routes = advance(positions, seed_choices);
  }
  record_initialization_elapsed();
  result.conflict_graph = make_graph(input, seed.assignment_node_indices, feedback,
                                     result.structural_adjacency,
                                     limits.conflict_guidance);
  if (result.candidate.has_value()) {
    result.assignment_node_indices = seed.assignment_node_indices;
    result.route_candidate_indices = best_seed_routes;
  }
  std::optional<detail::SearchCandidate> incumbent;
  std::optional<detail::IncrementalObjectiveState> objective_state;
  if (result.candidate.has_value()) {
    incumbent = detail::SearchCandidate{seed.assignment_node_indices, best_seed_routes,
                                        *result.candidate};
    if (limits.incremental_objective_enabled) {
      if (ace) ++result.ace_objective_initializations;
      objective_state = detail::IncrementalObjectiveState::create(input, *incumbent);
      if (ace && objective_state) ++result.ace_objective_initialization_successes;
    }
  }
  std::vector<std::uint64_t> scores(input.problem.functions.size());
  for (const auto& edge : result.conflict_graph) {
    ++scores[edge.first_function_index];
    ++scores[edge.second_function_index];
  }
  for (const auto& edge : result.structural_adjacency) {
    ++scores[edge.first_function_index];
    ++scores[edge.second_function_index];
  }
  std::vector<std::size_t> order(scores.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](const auto left, const auto right) {
    if (scores[left] != scores[right]) return scores[left] > scores[right];
    return left < right;
  });

  const auto max_size = std::min(limits.maximum_group_size, order.size());
  if (limits.maximum_function_groups == 0) {
    if (observe_wall()) return result;
    result.status = result.candidate.has_value() ? CfgrSearchStatus::CandidateFound
              : saw_route_candidate ? CfgrSearchStatus::NoFeasibleCandidate
                                    : CfgrSearchStatus::NoRouteCandidate;
    return result;
  }
  for (std::size_t group_size = 1; group_size <= max_size; ++group_size) {
    std::vector<std::size_t> group(group_size);
    std::iota(group.begin(), group.end(), 0);
    bool more_groups = true;
    while (more_groups) {
      if (observe_wall()) return result;
      if (limits.maximum_function_groups != 0 &&
          result.function_groups_examined >= limits.maximum_function_groups) {
        result.status = CfgrSearchStatus::SearchLimitReached;
        return result;
      }
      std::vector<std::size_t> functions(group_size);
      for (std::size_t index = 0; index < group_size; ++index) functions[index] = order[group[index]];
      ++result.function_groups_examined;
      std::vector<std::vector<std::size_t>> choices;
      for (const auto function : functions) {
        std::vector<std::size_t> nodes;
        for (const auto& node_id : input.problem.functions[function].allowed_nodes) {
          const auto node = index_of(input.problem.nodes, node_id);
          if (node != seed.assignment_node_indices[function]) nodes.push_back(node);
        }
        choices.push_back(std::move(nodes));
      }
      if (!empty_choice(choices)) {
        std::vector<std::size_t> node_positions(group_size);
        bool more_nodes = true;
        while (more_nodes) {
          if (observe_wall()) return result;
          if (result.assignment_candidates_examined >= limits.maximum_assignment_candidates) {
            result.status = CfgrSearchStatus::SearchLimitReached;
            return result;
          }
          auto assignment = seed.assignment_node_indices;
          for (std::size_t index = 0; index < group_size; ++index)
            assignment[functions[index]] = choices[index][node_positions[index]];
          ++result.assignment_candidates_examined;
          const auto route_choices = routes_for(input, assignment, endpoints);
          if (!empty_choice(route_choices)) {
            saw_route_candidate = true;
            std::vector<std::size_t> route_positions(route_choices.size());
            bool more_candidate_routes = true;
            while (more_candidate_routes) {
              if (observe_wall()) return result;
              if (result.route_candidate_evaluations >= limits.maximum_route_candidate_evaluations) {
                result.status = CfgrSearchStatus::SearchLimitReached;
                return result;
              }
              std::vector<std::size_t> routes;
              for (std::size_t edge = 0; edge < route_positions.size(); ++edge)
                routes.push_back(route_choices[edge][route_positions[edge]]);
              ++result.route_candidate_evaluations;
              SolverCandidateResult candidate = evaluate(
                  assignment, routes,
                  limits.incremental_objective_enabled && objective_state.has_value()
                      ? &*objective_state : nullptr);
              if (const auto fatal = fatal_status(candidate.status); fatal.has_value()) {
                if (ace) { ace->rollback(); ++result.ace_rollbacks; }
                result.status = *fatal;
                return result;
              }
              if (candidate.status == SolverCandidateStatus::Infeasible) ++result.infeasible_candidates;
              if (candidate.status == SolverCandidateStatus::Feasible &&
                  (!result.candidate.has_value() ||
                   candidate.objective->numerator < result.candidate->objective->numerator)) {
                result.candidate = std::move(candidate);
                result.selected_function_group = functions;
                result.assignment_node_indices = assignment;
                result.route_candidate_indices = routes;
                if (ace && ace->commit()) ++result.ace_selections;
                if (limits.incremental_objective_enabled) {
                  incumbent = detail::SearchCandidate{assignment, routes, *result.candidate};
                  if (ace) ++result.ace_objective_initializations;
                  objective_state = detail::IncrementalObjectiveState::create(input, *incumbent);
                  if (ace && objective_state) ++result.ace_objective_initialization_successes;
                }
              } else if (ace) {
                ace->rollback();
                ++result.ace_rollbacks;
              }
              more_candidate_routes = advance(route_positions, route_choices);
            }
          } else {
            ++result.assignments_without_route_candidates;
          }
          more_nodes = advance(node_positions, choices);
        }
      }
      next_combination(group, order.size(), more_groups);
    }
  }
  result.wall_elapsed_ns = clock_now() - started;
  if (result.wall_elapsed_ns >= limits.maximum_wall_time_ns) {
    result.wall_time_limit_reached = true;
    result.status = CfgrSearchStatus::SearchLimitReached;
    return result;
  }
  result.status = result.candidate.has_value() ? CfgrSearchStatus::CandidateFound
            : saw_route_candidate ? CfgrSearchStatus::NoFeasibleCandidate
                                  : CfgrSearchStatus::NoRouteCandidate;
  return result;
}

CfgrMultiSearchResult cfgr_conflict_graph_guided_multi_reallocation(
    const MappingSolverInput& input, const ScenarioAwareSearchStart& seed,
    const CfgrMultiSearchLimits limits) {
  const auto clock = [&] {
    if (limits.overall_clock_ns) return limits.overall_clock_ns();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
  };
  const auto started = clock();
   const bool own = limits.ace_validation_enabled || limits.candidate_cache_capacity != 0 || limits.input_validation_reuse_enabled ||
                   limits.adaptive_partial_validation_enabled || limits.dependency_partial_validation_enabled;
  const std::optional<MappingSolverInput> owned = own ? std::optional<MappingSolverInput>{input} : std::nullopt;
  const auto& stable_input = owned.has_value() ? *owned : input;
  CacheLifecycle cache{limits.candidate_cache_capacity};
  auto search_limits = limits;
  const auto preparation_elapsed = clock() - started;
  CfgrMultiSearchResult result;
  if (preparation_elapsed >= limits.maximum_wall_time_ns) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
  } else {
    search_limits.maximum_wall_time_ns -= preparation_elapsed;
    result = run_cfgr_multi_pass(stable_input, seed, search_limits, cache.get());
  }
  result.pre_search_elapsed_ns = preparation_elapsed;
  cache.finish(result);
  detail::finalize_cfgr_result(result, stable_input, limits.maximum_wall_time_ns,
                               started, clock, validate_mapping);
  return result;
}

static CfgrMultiSearchResult run_cfgr_multi_from_input(
    const MappingSolverInput& input, const CfgrMultiSearchLimits& input_limits) {
  const auto started = wall_clock_now_ns(input_limits);
  auto limits = input_limits;
  const auto maximum_wall_time_ns = limits.maximum_wall_time_ns;
  CacheLifecycle cache{limits.candidate_cache_capacity};
  ScenarioAwareSearchStart seed;
  seed.assignment_node_indices.reserve(input.problem.functions.size());
  for (const auto& function : input.problem.functions) {
    const auto node = function.allowed_nodes.empty()
        ? input.problem.nodes.size()
        : index_of(input.problem.nodes, function.allowed_nodes.front());
    seed.assignment_node_indices.push_back(node);
  }
  const auto initialization_elapsed = wall_clock_now_ns(limits) - started;
  if (initialization_elapsed >= maximum_wall_time_ns) {
    CfgrMultiSearchResult result;
    result.status = CfgrSearchStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
    result.initialization_elapsed_ns = initialization_elapsed;
    result.wall_elapsed_ns = initialization_elapsed;
    cache.finish(result);
    return result;
  }
  limits.maximum_wall_time_ns -= initialization_elapsed;

  CfgrMultiSearchResult result;
  result.initialization_elapsed_ns = initialization_elapsed;
  ScenarioAwareSearchStart current = seed;
  std::optional<MappingSolverObjectiveValue> incumbent_objective;
  bool first_pass = true;
  while (true) {
    const auto elapsed = wall_clock_now_ns(limits) - started;
    if (elapsed >= maximum_wall_time_ns) {
      result.status = CfgrSearchStatus::SearchLimitReached;
      result.wall_time_limit_reached = true;
      break;
    }
    const auto remaining = [&](const std::uint64_t limit,
                               const std::uint64_t used) {
      return used >= limit ? std::uint64_t{0} : limit - used;
    };
    CfgrMultiSearchLimits pass_limits = limits;
    pass_limits.maximum_function_groups =
        remaining(limits.maximum_function_groups, result.function_groups_examined);
    pass_limits.maximum_assignment_candidates =
        remaining(limits.maximum_assignment_candidates,
                  result.assignment_candidates_examined);
    pass_limits.maximum_route_candidate_evaluations =
        remaining(limits.maximum_route_candidate_evaluations,
                  result.route_candidate_evaluations);
    pass_limits.maximum_wall_time_ns = maximum_wall_time_ns - elapsed;
    if (pass_limits.maximum_assignment_candidates == 0 ||
        pass_limits.maximum_route_candidate_evaluations == 0) {
      result.status = CfgrSearchStatus::SearchLimitReached;
      break;
    }

    auto pass = run_cfgr_multi_pass(input, current, pass_limits,
                                    cache.get());
    result.function_groups_examined += pass.function_groups_examined;
    result.assignment_candidates_examined += pass.assignment_candidates_examined;
    result.route_candidate_evaluations += pass.route_candidate_evaluations;
    result.infeasible_candidates += pass.infeasible_candidates;
    result.solver_input_validation_calls += pass.solver_input_validation_calls;
    result.solver_input_validation_reuses += pass.solver_input_validation_reuses;
    result.candidate_cache_hits += pass.candidate_cache_hits;
    result.candidate_cache_misses += pass.candidate_cache_misses;
    result.candidate_cache_evictions += pass.candidate_cache_evictions;
    result.candidate_cache_lookups += pass.candidate_cache_lookups;
    result.candidate_cache_inserts += pass.candidate_cache_inserts;
    detail::saturating_add(result.candidate_cache_lookup_elapsed_ns,
                           pass.candidate_cache_lookup_elapsed_ns);
    detail::saturating_add(result.candidate_cache_insert_elapsed_ns,
                           pass.candidate_cache_insert_elapsed_ns);
    detail::saturating_add(result.candidate_cache_insert_only_elapsed_ns,
                           pass.candidate_cache_insert_only_elapsed_ns);
    detail::saturating_add(result.candidate_cache_eviction_elapsed_ns,
                           pass.candidate_cache_eviction_elapsed_ns);
    result.candidate_mapping_validation_calls += pass.candidate_mapping_validation_calls;
    result.partial_validation_calls += pass.partial_validation_calls;
    result.partial_validation_fallbacks += pass.partial_validation_fallbacks;
    result.partial_final_verification_calls += pass.partial_final_verification_calls;
    result.dependency_partial_validation_calls += pass.dependency_partial_validation_calls;
    result.dependency_partial_fallbacks += pass.dependency_partial_fallbacks;
    result.ace_initializations += pass.ace_initializations;
    result.ace_unavailable_passes += pass.ace_unavailable_passes;
    result.ace_incremental_calls += pass.ace_incremental_calls;
    result.ace_full_fallback_calls += pass.ace_full_fallback_calls;
    result.ace_selections += pass.ace_selections;
    result.ace_rollbacks += pass.ace_rollbacks;
    result.ace_objective_delta_calls += pass.ace_objective_delta_calls;
    result.ace_objective_full_calls += pass.ace_objective_full_calls;
    result.ace_objective_initializations += pass.ace_objective_initializations;
    result.ace_objective_initialization_successes += pass.ace_objective_initialization_successes;
    result.ace_nonlink_incremental_calls += pass.ace_nonlink_incremental_calls;
    result.ace_nonlink_fallback_calls += pass.ace_nonlink_fallback_calls;
    result.ace_nonlink_fallback_invalid_model += pass.ace_nonlink_fallback_invalid_model;
    result.ace_nonlink_fallback_route_bounds += pass.ace_nonlink_fallback_route_bounds;
    result.ace_nonlink_fallback_nonlink_bounds += pass.ace_nonlink_fallback_nonlink_bounds;
    result.ace_nonlink_fallback_candidate_shape += pass.ace_nonlink_fallback_candidate_shape;
    result.ace_nonlink_fallback_no_state += pass.ace_nonlink_fallback_no_state;
    result.ace_nonlink_fallback_policy += pass.ace_nonlink_fallback_policy;
    result.ace_nonlink_changed_functions += pass.ace_nonlink_changed_functions;
    result.ace_nonlink_cpu_functions += pass.ace_nonlink_cpu_functions;
    result.ace_nonlink_memory_functions += pass.ace_nonlink_memory_functions;
    result.ace_nonlink_affinity_functions += pass.ace_nonlink_affinity_functions;
    result.ace_nonlink_relation_groups += pass.ace_nonlink_relation_groups;
    result.ace_nonlink_deadline_functions += pass.ace_nonlink_deadline_functions;
    result.candidate_cache_peak_entries = std::max(result.candidate_cache_peak_entries,
                                                   pass.candidate_cache_peak_entries);
    result.candidate_cache_peak_key_index_elements = std::max(
        result.candidate_cache_peak_key_index_elements, pass.candidate_cache_peak_key_index_elements);
    result.assignments_without_route_candidates += pass.assignments_without_route_candidates;
    result.wall_time_limit_reached = result.wall_time_limit_reached ||
                                     pass.wall_time_limit_reached;
    result.conflict_graph = std::move(pass.conflict_graph);
    result.structural_adjacency = std::move(pass.structural_adjacency);
    result.selected_function_group = std::move(pass.selected_function_group);
    if (first_pass) {
      result.initialization_assignment_candidates = pass.initialization_assignment_candidates;
      result.initialization_route_candidate_evaluations =
          pass.initialization_route_candidate_evaluations;
      result.initialization_elapsed_ns += pass.initialization_elapsed_ns;
      first_pass = false;
    }

    bool accepted = false;
    if (pass.candidate.has_value() &&
        (!incumbent_objective.has_value() ||
         pass.candidate->objective->numerator < incumbent_objective->numerator)) {
      accepted = true;
      result.candidate = std::move(pass.candidate);
      result.assignment_node_indices = pass.assignment_node_indices;
      result.route_candidate_indices = pass.route_candidate_indices;
      current.assignment_node_indices = result.assignment_node_indices;
      incumbent_objective = result.candidate->objective;
      if (!result.selected_function_group.empty()) {
        result.winning_conflict_graph = result.conflict_graph;
        result.winning_structural_adjacency = result.structural_adjacency;
        result.winning_selected_function_group = result.selected_function_group;
      }
    }

    result.status = pass.status;
    if (pass.status != CfgrSearchStatus::CandidateFound || !accepted ||
        pass.function_groups_examined == 0) {
      break;
    }
  }
  result.wall_elapsed_ns = wall_clock_now_ns(limits) - started;
  if (result.wall_elapsed_ns >= maximum_wall_time_ns) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
  }
  cache.finish(result);
  return result;
}

CfgrMultiSearchResult cfgr_conflict_graph_guided_multi_from_input(
    const MappingSolverInput& input, const CfgrMultiSearchLimits limits) {
  const auto clock = [&] {
    if (limits.overall_clock_ns) return limits.overall_clock_ns();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
  };
  const auto started = clock();
  const bool own = limits.ace_validation_enabled || limits.candidate_cache_capacity != 0 || limits.input_validation_reuse_enabled ||
                   limits.adaptive_partial_validation_enabled || limits.dependency_partial_validation_enabled;
  const std::optional<MappingSolverInput> owned = own ? std::optional<MappingSolverInput>{input} : std::nullopt;
  const auto& stable_input = owned.has_value() ? *owned : input;
  auto search_limits = limits;
  const auto preparation_elapsed = clock() - started;
  CfgrMultiSearchResult result;
  if (preparation_elapsed >= limits.maximum_wall_time_ns) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
  } else {
    search_limits.maximum_wall_time_ns -= preparation_elapsed;
    result = run_cfgr_multi_from_input(stable_input, search_limits);
  }
  result.pre_search_elapsed_ns = preparation_elapsed;
  detail::finalize_cfgr_result(result, stable_input, limits.maximum_wall_time_ns,
                               started, clock, validate_mapping);
  return result;
}

}
