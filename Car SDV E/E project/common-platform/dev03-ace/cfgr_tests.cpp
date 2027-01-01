#include "mapping_solver_fixture.hpp"
#include "cfgr_adapter.hpp"
#include "cfgr_finite_oracle.hpp"
#include <cstdlib>
#include <iostream>

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::solver_fixture;
void require(bool value, const char* label) {
  if (!value) { std::cerr << "FAIL " << label << '\n'; std::exit(1); }
}
bool same_report(const MappingValidationReport& first, const MappingValidationReport& second) {
  if (first.status != second.status || first.issues.size() != second.issues.size()) return false;
  for (std::size_t index = 0; index < first.issues.size(); ++index) {
    const auto& left = first.issues[index]; const auto& right = second.issues[index];
    if (left.code != right.code || left.subject_id != right.subject_id || left.scenario_id != right.scenario_id ||
        left.observed_value != right.observed_value || left.limit_value != right.limit_value) return false;
  }
  return true;
}
bool same_graph(const std::vector<CfgrConflictEdge>& first, const std::vector<CfgrConflictEdge>& second) {
  if (first.size() != second.size()) return false;
  for (std::size_t index = 0; index < first.size(); ++index) {
    const auto& a = first[index]; const auto& b = second[index];
    if (a.first_function_index != b.first_function_index || a.second_function_index != b.second_function_index ||
        a.kind != b.kind || a.issue_code != b.issue_code || a.resource_id != b.resource_id) return false;
  }
  return true;
}
bool same_candidate(const SolverCandidateResult& first, const SolverCandidateResult& second) {
  if (first.status != second.status || first.mapping.has_value() != second.mapping.has_value() ||
      first.validation.has_value() != second.validation.has_value() ||
      first.objective.has_value() != second.objective.has_value()) return false;
  if (first.validation && !same_report(*first.validation, *second.validation)) return false;
  if (first.mapping) {
    if (first.mapping->assignments.size() != second.mapping->assignments.size() ||
        first.mapping->routes.size() != second.mapping->routes.size()) return false;
    for (std::size_t i = 0; i < first.mapping->assignments.size(); ++i)
      if (first.mapping->assignments[i].function_id != second.mapping->assignments[i].function_id ||
          first.mapping->assignments[i].node_id != second.mapping->assignments[i].node_id) return false;
    for (std::size_t i = 0; i < first.mapping->routes.size(); ++i)
      if (first.mapping->routes[i].edge_id != second.mapping->routes[i].edge_id ||
          first.mapping->routes[i].link_ids != second.mapping->routes[i].link_ids) return false;
  }
  return !first.objective || (first.objective->numerator == second.objective->numerator &&
      first.objective->denominator == second.objective->denominator &&
      first.objective->scenario_peak_cpu_ppm == second.objective->scenario_peak_cpu_ppm &&
      first.objective->scenario_routed_traffic_bytes_per_second == second.objective->scenario_routed_traffic_bytes_per_second);
}
int main() {
  {
    const auto input = cfgr_finite::fixture(true, SolverObjectiveKind::NominalWeightedMean);
    dev03::CfgrAdapter adapter(input, {});
    CfgrMultiSearchResult counters;
    bool anchored = false;
    for (std::size_t mask = 0; mask < 8 && !anchored; ++mask) {
      const std::vector<std::size_t> assignments{mask & 1U, (mask >> 1U) & 1U, (mask >> 2U) & 1U};
      for (std::size_t route = 0; route < 6; ++route) {
        const auto result = adapter.evaluate(assignments, {route}, nullptr, counters);
        if (result.status == SolverCandidateStatus::Feasible) { anchored = adapter.commit(); break; }
        adapter.rollback();
      }
    }
    require(anchored, "small oracle anchor");
    for (std::size_t mask = 0; mask < 8; ++mask) {
      const std::vector<std::size_t> assignments{mask & 1U, (mask >> 1U) & 1U, (mask >> 2U) & 1U};
      for (std::size_t route = 0; route < 6; ++route) {
        const auto expected = cfgr_finite::oracle(input, assignments, {route});
        const auto actual = adapter.evaluate(assignments, {route}, nullptr, counters);
        require(expected.status == actual.status, "small oracle status after rollback");
        if (expected.validation) require(actual.validation && same_report(*expected.validation, *actual.validation), "small oracle ordered issues");
        if (expected.objective) require(actual.objective && expected.objective->numerator == actual.objective->numerator &&
            expected.objective->denominator == actual.objective->denominator &&
            expected.objective->scenario_peak_cpu_ppm == actual.objective->scenario_peak_cpu_ppm &&
            expected.objective->scenario_routed_traffic_bytes_per_second == actual.objective->scenario_routed_traffic_bytes_per_second,
            "small oracle objective");
        adapter.rollback();
      }
    }
    require(counters.ace_incremental_calls > 0, "small oracle incremental path");
  }
  for (const std::size_t size : {8U, 16U, 32U}) {
    const DiversifiedFixtureConfig config{size, 4, 2, 2, 2, 1, 1, 1, 1000000, 1024, 1000000,
        SizeControlledPartition::Train, 101, SolverObjectiveKind::NominalWeightedMean,
        {1, 10, 1, 1000000, 1000000}};
    const auto input = make_diversified_input(config);
    CfgrMultiSearchLimits limits;
    limits.maximum_function_groups = 4;
    limits.maximum_assignment_candidates = 32;
    limits.maximum_route_candidate_evaluations = 32;
    limits.maximum_group_size = 1;
    limits.wall_clock_ns = [] { return std::uint64_t{0}; };
    limits.overall_clock_ns = [] { return std::uint64_t{0}; };
    std::vector<SolverCandidateResult> baseline_trace, ace_trace;
    limits.candidate_observer = [&](const auto& candidate) { baseline_trace.push_back(candidate); };
    const auto baseline = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    limits.ace_validation_enabled = true;
    limits.candidate_observer = [&](const auto& candidate) { ace_trace.push_back(candidate); };
    const auto accelerated = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    require(baseline_trace.size() == ace_trace.size(), "candidate trace size");
    for (std::size_t index = 0; index < baseline_trace.size(); ++index)
      require(same_candidate(baseline_trace[index], ace_trace[index]), "exact candidate trace");
    limits.candidate_observer = {};
    require(baseline.status == accelerated.status, "status equivalence");
    require(baseline.assignment_node_indices == accelerated.assignment_node_indices &&
            baseline.route_candidate_indices == accelerated.route_candidate_indices, "selected candidate equivalence");
    require(baseline.function_groups_examined == accelerated.function_groups_examined &&
            baseline.assignment_candidates_examined == accelerated.assignment_candidates_examined &&
            baseline.route_candidate_evaluations == accelerated.route_candidate_evaluations &&
            baseline.infeasible_candidates == accelerated.infeasible_candidates, "search work equivalence");
    require(baseline.candidate.has_value() == accelerated.candidate.has_value(), "candidate availability");
    require(same_graph(baseline.conflict_graph, accelerated.conflict_graph) &&
            same_graph(baseline.structural_adjacency, accelerated.structural_adjacency) &&
            baseline.selected_function_group == accelerated.selected_function_group, "conflict feedback equivalence");
    if (baseline.candidate) {
      require(baseline.candidate->status == accelerated.candidate->status, "candidate status");
      require(same_report(*baseline.candidate->validation, *accelerated.candidate->validation), "ordered final report");
      require(baseline.candidate->objective->numerator == accelerated.candidate->objective->numerator &&
              baseline.candidate->objective->denominator == accelerated.candidate->objective->denominator &&
              baseline.candidate->objective->scenario_peak_cpu_ppm == accelerated.candidate->objective->scenario_peak_cpu_ppm &&
              baseline.candidate->objective->scenario_routed_traffic_bytes_per_second == accelerated.candidate->objective->scenario_routed_traffic_bytes_per_second, "objective equivalence");
      require(accelerated.final_incumbent_validation_calls == 1 && accelerated.final_incumbent_validation_passed, "fresh final validation");
    }
    require(accelerated.ace_incremental_calls > 0 && accelerated.ace_selections > 0 &&
            accelerated.ace_rollbacks > 0, "ACE actually used");
    require(accelerated.ace_objective_delta_calls > 0 && accelerated.ace_objective_full_calls > 0,
            "objective delta and initialization exercised");
    for (unsigned flags = 1; flags < 32; ++flags) {
      limits.ace_nonlink_cpu = flags & 1U;
      limits.ace_nonlink_memory = flags & 2U;
      limits.ace_nonlink_affinity = flags & 4U;
      limits.ace_nonlink_relations = flags & 8U;
      limits.ace_nonlink_deadline = flags & 16U;
      ace_trace.clear();
      limits.candidate_observer = [&](const auto& candidate) { ace_trace.push_back(candidate); };
      const auto ablation = cfgr_conflict_graph_guided_multi_from_input(input, limits);
      require(ablation.status == baseline.status && ablation.assignment_node_indices == baseline.assignment_node_indices &&
              ablation.route_candidate_indices == baseline.route_candidate_indices &&
              ablation.route_candidate_evaluations == baseline.route_candidate_evaluations &&
              ablation.ace_nonlink_incremental_calls > 0 && ablation.final_incumbent_validation_passed,
              "nonlink ablation search equivalence and activation");
      require(ace_trace.size() == baseline_trace.size(), "nonlink trace count");
      for (std::size_t index = 0; index < baseline_trace.size(); ++index)
        require(same_candidate(baseline_trace[index], ace_trace[index]), "nonlink candidate trace");
    }
    limits.ace_nonlink_cpu = limits.ace_nonlink_memory = limits.ace_nonlink_affinity = false;
    limits.ace_nonlink_relations = limits.ace_nonlink_deadline = false;
    limits.candidate_observer = {};
    limits.ace_fusion_enabled = false;
    const auto unfused = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    require(unfused.status == baseline.status && unfused.assignment_node_indices == baseline.assignment_node_indices &&
            unfused.route_candidate_indices == baseline.route_candidate_indices && unfused.ace_incremental_calls > 0,
            "unfused equivalence");
    limits.ace_adaptive_enabled = true;
    const auto adaptive = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    require(adaptive.status == baseline.status && adaptive.assignment_node_indices == baseline.assignment_node_indices &&
            adaptive.route_candidate_indices == baseline.route_candidate_indices, "adaptive equivalence");
    limits.incremental_objective_enabled = false;
    const auto full_objective = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    require(full_objective.status == baseline.status && full_objective.assignment_node_indices == baseline.assignment_node_indices &&
            full_objective.route_candidate_indices == baseline.route_candidate_indices &&
            full_objective.ace_objective_delta_calls == 0, "full objective control");
    limits.candidate_cache_capacity = 16;
    const auto cache_fallback = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    require(cache_fallback.ace_initializations == 0 && cache_fallback.ace_unavailable_passes > 0,
            "cache incompatibility is explicit");
    std::cout << "PASS CFGR F=" << size << "\n";
  }
}
