#pragma once

#include "ee/mapping_solver.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cfgr_study {
using namespace zonalsdv::ee;

template <typename T>
std::size_t index_of(const std::vector<T>& values, const std::string& id) {
  for (std::size_t index = 0; index < values.size(); ++index)
    if (values[index].id == id) return index;
  return values.size();
}

inline std::uint64_t ceil_div(const std::uint64_t value, const std::uint64_t divisor) {
  return value / divisor + (value % divisor != 0 ? 1 : 0);
}

inline bool supported_domain(const MappingSolverInput& input) {
  const auto& problem = input.problem;
  const bool cpu = problem.functions.size() == 5 && problem.nodes.size() == 2 &&
                   problem.scenarios.size() == 1 && problem.edges.empty() && problem.relations.empty();
  const bool diversified = (problem.functions.size() == 8 || problem.functions.size() == 16) &&
                           problem.nodes.size() == 4 && problem.scenarios.size() == 2 &&
                           (problem.relations.empty() || problem.relations.size() == 2);
  if (!cpu && !diversified) return false;
  if (problem.functions.empty() || problem.functions.size() > 16 || problem.nodes.empty() ||
      problem.nodes.size() > 4 || problem.scenarios.empty() || problem.scenarios.size() > 2 ||
      problem.edges.size() > 42 || problem.links.size() > 12 ||
      input.route_candidates.size() != problem.edges.size() ||
      input.objective.scenario_weights.size() != problem.scenarios.size() ||
      input.objective.kind != SolverObjectiveKind::RobustWorst ||
      input.objective.cpu_weight != 10 || input.objective.traffic_weight != 1 ||
      input.objective.cpu_scale_ppm != 1'000'000 ||
      (input.objective.traffic_scale_bytes_per_second != 100 &&
       input.objective.traffic_scale_bytes_per_second != 1'000'000)) return false;
  if ((cpu && input.objective.traffic_scale_bytes_per_second != 100) ||
      (diversified && input.objective.traffic_scale_bytes_per_second != 1'000'000)) return false;
  for (const auto& weight : input.objective.scenario_weights) if (weight.weight != 1) return false;
  for (const auto& node : problem.nodes)
    if (node.cpu_capacity_microcores == 0 || node.cpu_capacity_microcores > 100'000'000 ||
        node.memory_capacity_bytes > 100'000'000 ||
        (diversified && (node.cpu_capacity_microcores != 4'000'000 ||
                         node.memory_capacity_bytes != 100'000'000))) return false;
  if (cpu && (problem.nodes[0].cpu_capacity_microcores != 4'000'000 ||
              problem.nodes[1].cpu_capacity_microcores != 100'000'000)) return false;
  for (const auto& function : problem.functions) {
    if (function.memory_bytes > 16 || !function.required_interfaces.empty() || !function.io_zone.empty())
      return false;
    for (const auto& period : function.periods)
      if (period.period_ns != (cpu ? 1'000'000U : 10'000'000U)) return false;
    for (const auto& cost : function.cpu_costs)
      if (cost.execution_ns_per_job > 1'000'000) return false;
  }
  for (const auto& relation : problem.relations)
    if (relation.kind != FunctionRelationKind::ColocateNode || relation.function_ids.size() != 2) return false;
  for (const auto& edge : problem.edges) {
    if (edge.payload_bytes > 1024) return false;
    for (const auto& rate : edge.rates)
      if (rate.messages_numerator > 100 || rate.messages_denominator != 1) return false;
  }
  for (const auto& set : input.route_candidates)
    for (const auto& route : set.candidates) if (route.link_ids.size() > 1) return false;
  return true;
}

inline std::optional<SolverCandidateResult> oracle(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment,
    const std::vector<std::size_t>& route_indices) {
  if (!supported_domain(input)) return std::nullopt;
  const auto& problem = input.problem;
  if (assignment.size() != problem.functions.size() || route_indices.size() != problem.edges.size())
    return SolverCandidateResult{SolverCandidateStatus::InvalidIndices, {}, {}, {}};
  FunctionMapping mapping;
  for (std::size_t index = 0; index < assignment.size(); ++index) {
    if (assignment[index] >= problem.nodes.size())
      return SolverCandidateResult{SolverCandidateStatus::InvalidIndices, {}, {}, {}};
    const auto& function = problem.functions[index];
    const auto& node = problem.nodes[assignment[index]];
    if (std::find(function.allowed_nodes.begin(), function.allowed_nodes.end(), node.id) ==
        function.allowed_nodes.end()) return std::nullopt;
    mapping.assignments.push_back({function.id, node.id});
  }
  for (std::size_t edge_index = 0; edge_index < problem.edges.size(); ++edge_index) {
    const auto& edge = problem.edges[edge_index];
    const auto source = index_of(problem.functions, edge.source_function_id);
    const auto destination = index_of(problem.functions, edge.destination_function_id);
    if (source == problem.functions.size() || destination == problem.functions.size()) return std::nullopt;
    const auto& candidates = input.route_candidates[edge_index].candidates;
    if (route_indices[edge_index] >= candidates.size())
      return SolverCandidateResult{SolverCandidateStatus::InvalidIndices, {}, {}, {}};
    const auto& route = candidates[route_indices[edge_index]];
    if (route.source_node_index != assignment[source] || route.destination_node_index != assignment[destination])
      return SolverCandidateResult{SolverCandidateStatus::InvalidIndices, {}, {}, {}};
    if (route.link_ids.empty() != (assignment[source] == assignment[destination])) return std::nullopt;
    if (!route.link_ids.empty()) {
      const auto link = index_of(problem.links, route.link_ids.front());
      if (link == problem.links.size() || problem.links[link].source_node_id != problem.nodes[assignment[source]].id ||
          problem.links[link].destination_node_id != problem.nodes[assignment[destination]].id) return std::nullopt;
    }
    mapping.routes.push_back({edge.id, route.link_ids});
  }

  std::vector<MappingIssue> issues;
  std::vector<std::uint64_t> memory(problem.nodes.size());
  for (std::size_t index = 0; index < assignment.size(); ++index)
    memory[assignment[index]] += problem.functions[index].memory_bytes;
  for (std::size_t node = 0; node < problem.nodes.size(); ++node)
    if (memory[node] > problem.nodes[node].memory_capacity_bytes)
      issues.push_back({MappingIssueCode::MemoryCapacityExceeded, problem.nodes[node].id,
                        std::nullopt, memory[node], problem.nodes[node].memory_capacity_bytes});
  for (const auto& relation : problem.relations) {
    const auto first = index_of(problem.functions, relation.function_ids[0]);
    const auto second = index_of(problem.functions, relation.function_ids[1]);
    if (first == problem.functions.size() || second == problem.functions.size()) return std::nullopt;
    if (assignment[first] != assignment[second])
      issues.push_back({MappingIssueCode::ColocationViolation, relation.function_ids[1], std::nullopt,
                        assignment[second], assignment[first]});
  }
  std::vector<std::uint64_t> peaks, traffics;
  for (const auto& scenario : problem.scenarios) {
    std::vector<std::uint64_t> cpu(problem.nodes.size()), link_load(problem.links.size());
    for (std::size_t index = 0; index < assignment.size(); ++index) {
      const auto& function = problem.functions[index];
      const auto period = std::find_if(function.periods.begin(), function.periods.end(),
          [&](const auto& value) { return value.scenario_id == scenario.id; });
      const auto cost = std::find_if(function.cpu_costs.begin(), function.cpu_costs.end(),
          [&](const auto& value) { return value.scenario_id == scenario.id &&
                                          value.node_id == problem.nodes[assignment[index]].id; });
      if (period == function.periods.end() || cost == function.cpu_costs.end()) return std::nullopt;
      if (cost->execution_ns_per_job > function.relative_deadline_ns)
        issues.push_back({MappingIssueCode::ExecutionCostExceedsDeadline, function.id, scenario.id,
                          cost->execution_ns_per_job, function.relative_deadline_ns});
      cpu[assignment[index]] += ceil_div(cost->execution_ns_per_job * 1'000'000, period->period_ns);
    }
    std::uint64_t peak = 0;
    for (std::size_t node = 0; node < problem.nodes.size(); ++node) {
      if (cpu[node] > problem.nodes[node].cpu_capacity_microcores)
        issues.push_back({MappingIssueCode::CpuCapacityExceeded, problem.nodes[node].id, scenario.id,
                          cpu[node], problem.nodes[node].cpu_capacity_microcores});
      peak = std::max(peak, ceil_div(cpu[node] * 1'000'000, problem.nodes[node].cpu_capacity_microcores));
    }
    peaks.push_back(peak);
    std::uint64_t traffic_sum = 0;
    for (std::size_t edge_index = 0; edge_index < problem.edges.size(); ++edge_index) {
      const auto& edge = problem.edges[edge_index];
      const auto rate = std::find_if(edge.rates.begin(), edge.rates.end(),
          [&](const auto& value) { return value.scenario_id == scenario.id; });
      if (rate == edge.rates.end()) return std::nullopt;
      const auto traffic = ceil_div(edge.payload_bytes * rate->messages_numerator, rate->messages_denominator);
      const auto& path = input.route_candidates[edge_index].candidates[route_indices[edge_index]].link_ids;
      traffic_sum += traffic * path.size();
      for (const auto& id : path) link_load[index_of(problem.links, id)] += traffic;
    }
    for (std::size_t link = 0; link < problem.links.size(); ++link)
      if (link_load[link] > problem.links[link].bandwidth_bytes_per_second)
        issues.push_back({MappingIssueCode::LinkBandwidthExceeded, problem.links[link].id, scenario.id,
                          link_load[link], problem.links[link].bandwidth_bytes_per_second});
    traffics.push_back(traffic_sum);
  }
  const bool feasible = issues.empty();
  MappingValidationReport report{feasible ? MappingValidationStatus::Feasible
                                           : MappingValidationStatus::InfeasibleMapping, std::move(issues)};
  if (!feasible)
    return SolverCandidateResult{SolverCandidateStatus::Infeasible, std::move(mapping), std::move(report), {}};
  std::uint64_t weights = 0, weighted_traffic = 0, worst = 0;
  for (std::size_t index = 0; index < peaks.size(); ++index) {
    const auto weight = input.objective.scenario_weights[index].weight;
    weights += weight;
    weighted_traffic += weight * traffics[index];
    worst = std::max(worst, peaks[index]);
  }
  MappingSolverObjectiveValue objective{
      input.objective.cpu_weight * worst * weights * input.objective.traffic_scale_bytes_per_second +
          input.objective.traffic_weight * weighted_traffic * input.objective.cpu_scale_ppm,
      weights * input.objective.cpu_scale_ppm * input.objective.traffic_scale_bytes_per_second,
      std::move(peaks), std::move(traffics)};
  return SolverCandidateResult{SolverCandidateStatus::Feasible, std::move(mapping), std::move(report),
                               std::move(objective)};
}
}
