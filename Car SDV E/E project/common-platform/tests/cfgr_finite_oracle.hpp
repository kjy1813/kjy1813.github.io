#pragma once

#include "ee/mapping_solver.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cfgr_finite {
using namespace zonalsdv::ee;

inline MappingSolverInput fixture(const bool routed, const SolverObjectiveKind kind) {
  MappingProblem problem;
  problem.scenarios = routed ? std::vector<ScenarioSpec>{{"s0"}, {"s1"}}
                            : std::vector<ScenarioSpec>{{"s0"}};
  problem.nodes = routed ? std::vector<NodeSpec>{{"n0", 450'000, 100, {}, {}, "d0"},
                                                  {"n1", 600'000, 100, {}, {}, "d1"},
                                                  {"n2", 1'000'000, 100, {}, {}, "d2"}}
                         : std::vector<NodeSpec>{{"n0", 650'000, 100, {}, {}, "d0"},
                                                  {"n1", 950'000, 100, {}, {}, "d1"}};
  const std::size_t functions = routed ? 3 : 5;
  for (std::size_t index = 0; index < functions; ++index) {
    FunctionSpec function;
    function.id = "F" + std::to_string(index);
    function.memory_bytes = 0;
    function.allowed_nodes = {"n0", "n1"};
    function.relative_deadline_ns = routed ? 700'003 : 900'001 + index * 1009;
    for (std::size_t scenario = 0; scenario < problem.scenarios.size(); ++scenario) {
      const auto period = routed ? (scenario == 0 ? 900'001 : 700'003)
                                 : 900'001 + index * 1009;
      function.periods.push_back({problem.scenarios[scenario].id, period});
      const auto cost0 = scenario == 0 ? 80'003 + index * 31'019 : 170'001 + index * 40'013;
      const auto cost1 = scenario == 0 ? 190'007 + index * 19'021 : 110'011 + index * 60'017;
      function.cpu_costs.push_back({problem.scenarios[scenario].id, "n0", cost0});
      function.cpu_costs.push_back({problem.scenarios[scenario].id, "n1", cost1});
    }
    problem.functions.push_back(std::move(function));
  }
  std::vector<EdgeRouteCandidateSet> routes;
  if (routed) {
    problem.links = {{"d01", "n0", "n1", 8}, {"d02", "n0", "n2", 100},
                     {"d21", "n2", "n1", 100}, {"d10", "n1", "n0", 100},
                     {"d12", "n1", "n2", 100}, {"d20", "n2", "n0", 100}};
    problem.edges = {{"edge", "F0", "F1", 5, {{"s0", 3, 2}, {"s1", 5, 2}}}};
    problem.relations = {{FunctionRelationKind::SeparateNode, {"F0", "F2"}}};
    routes = {{"edge", {{0, 0, {}}, {1, 1, {}}, {0, 1, {"d01"}},
                          {0, 1, {"d02", "d21"}}, {1, 0, {"d10"}},
                          {1, 0, {"d12", "d20"}}}}};
  }
  SolverObjectiveConfig objective{kind, {{"s0", 2}}, 3, 1, 1'000'000, 1000};
  if (routed) objective.scenario_weights.push_back({"s1", 3});
  return {std::move(problem), std::move(routes), std::move(objective)};
}

inline std::uint64_t ceiling(const std::uint64_t value, const std::uint64_t divisor) {
  return value / divisor + (value % divisor != 0 ? 1 : 0);
}

inline SolverCandidateResult oracle(const MappingSolverInput& input,
                                    const std::vector<std::size_t>& assignment,
                                    const std::vector<std::size_t>& routes) {
  const bool routed = !input.problem.edges.empty();
  if (routed) {
    const auto& path = input.route_candidates[0].candidates[routes[0]];
    if (path.source_node_index != assignment[0] || path.destination_node_index != assignment[1])
      return {SolverCandidateStatus::InvalidIndices, std::nullopt, std::nullopt, std::nullopt};
  }
  FunctionMapping mapping;
  for (std::size_t index = 0; index < assignment.size(); ++index)
    mapping.assignments.push_back({input.problem.functions[index].id, input.problem.nodes[assignment[index]].id});
  if (routed) mapping.routes.push_back({"edge", input.route_candidates[0].candidates[routes[0]].link_ids});

  std::vector<MappingIssue> issues;
  for (std::size_t function = 0; function < assignment.size(); ++function)
    if (assignment[function] == 2)
      issues.push_back({MappingIssueCode::NodeAffinityViolation,
                        input.problem.functions[function].id, std::nullopt, 0, 0});
  if (routed && assignment[0] == assignment[2])
    issues.push_back({MappingIssueCode::SeparationViolation, "F2", std::nullopt, assignment[2], 0});
  std::vector<std::uint64_t> peaks;
  std::vector<std::uint64_t> traffics;
  for (std::size_t scenario = 0; scenario < input.problem.scenarios.size(); ++scenario) {
    std::vector<std::uint64_t> loads(input.problem.nodes.size());
    for (std::size_t function = 0; function < assignment.size(); ++function) {
      const auto& spec = input.problem.functions[function];
      const auto execution = assignment[function] == 2
          ? std::uint64_t{0} : spec.cpu_costs[scenario * 2 + assignment[function]].execution_ns_per_job;
      loads[assignment[function]] += ceiling(execution * 1'000'000, spec.periods[scenario].period_ns);
    }
    std::uint64_t peak = 0;
    for (std::size_t node = 0; node < loads.size(); ++node) {
      const auto capacity = input.problem.nodes[node].cpu_capacity_microcores;
      if (loads[node] > capacity)
        issues.push_back({MappingIssueCode::CpuCapacityExceeded, input.problem.nodes[node].id,
                          input.problem.scenarios[scenario].id, loads[node], capacity});
      peak = std::max(peak, ceiling(loads[node] * 1'000'000, capacity));
    }
    peaks.push_back(peak);
    std::uint64_t total_traffic = 0;
    if (routed) {
      const auto& edge = input.problem.edges[0];
      const auto& rate = edge.rates[scenario];
      const auto traffic = ceiling(edge.payload_bytes * rate.messages_numerator, rate.messages_denominator);
      const auto& path = input.route_candidates[0].candidates[routes[0]].link_ids;
      total_traffic = traffic * path.size();
      for (const auto& link : input.problem.links) {
        if (std::find(path.begin(), path.end(), link.id) != path.end() && traffic > link.bandwidth_bytes_per_second)
          issues.push_back({MappingIssueCode::LinkBandwidthExceeded, link.id,
                            input.problem.scenarios[scenario].id, traffic, link.bandwidth_bytes_per_second});
      }
    }
    traffics.push_back(total_traffic);
  }
  const bool feasible = issues.empty();
  MappingValidationReport report{feasible ? MappingValidationStatus::Feasible
                                           : MappingValidationStatus::InfeasibleMapping,
                                 std::move(issues)};
  if (!feasible)
    return {SolverCandidateStatus::Infeasible, std::move(mapping), std::move(report), std::nullopt};
  std::uint64_t weight_sum = 0, weighted_cpu = 0, weighted_traffic = 0, worst_cpu = 0;
  for (std::size_t index = 0; index < peaks.size(); ++index) {
    const auto weight = input.objective.scenario_weights[index].weight;
    weight_sum += weight;
    weighted_cpu += peaks[index] * weight;
    weighted_traffic += traffics[index] * weight;
    worst_cpu = std::max(worst_cpu, peaks[index]);
  }
  const auto cpu = input.objective.kind == SolverObjectiveKind::RobustWorst
      ? worst_cpu * weight_sum : weighted_cpu;
  MappingSolverObjectiveValue objective{
      input.objective.cpu_weight * cpu * input.objective.traffic_scale_bytes_per_second +
          input.objective.traffic_weight * weighted_traffic * input.objective.cpu_scale_ppm,
      weight_sum * input.objective.cpu_scale_ppm * input.objective.traffic_scale_bytes_per_second,
      std::move(peaks), std::move(traffics)};
  return {SolverCandidateStatus::Feasible, std::move(mapping), std::move(report), std::move(objective)};
}
}
