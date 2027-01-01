#include "nonlink.hpp"
#include <algorithm>

namespace zonalsdv::ee::dev03 {
NonlinkState NonlinkProgram::initial(const std::vector<std::size_t>& nodes) const {
  NonlinkState state;
  state.nodes = nodes;
  state.memory.assign(problem_.nodes.size(), 0);
  state.cpu.assign(problem_.scenarios.size(), std::vector<std::uint64_t>(problem_.nodes.size(), 0));
  state.deadlines.resize(problem_.scenarios.size());
  for (std::size_t function = 0; function < nodes.size(); ++function) {
    state.memory[nodes[function]] += problem_.functions[function].memory_bytes;
    state.affinity.push_back(affinity_issues(function, nodes[function]));
    for (std::size_t scenario = 0; scenario < problem_.scenarios.size(); ++scenario) {
      state.cpu[scenario][nodes[function]] += utilization_[scenario][function][nodes[function]];
      state.deadlines[scenario].push_back(deadline_issues(scenario, function, nodes[function]));
    }
  }
  for (std::size_t relation = 0; relation < problem_.relations.size(); ++relation)
    state.relations.push_back(relation_issues(relation, nodes));
  return state;
}

NonlinkState NonlinkProgram::transition(const NonlinkState& previous, const std::vector<std::size_t>& nodes,
                                        NonlinkWork& work) const {
  auto next = previous;
  std::vector<bool> changed(nodes.size());
  for (std::size_t function = 0; function < nodes.size(); ++function) {
    changed[function] = nodes[function] != previous.nodes[function];
    if (changed[function]) ++work.changed_functions;
  }
  if (!options_.memory) std::fill(next.memory.begin(), next.memory.end(), 0);
  if (!options_.cpu) for (auto& scenario : next.cpu) std::fill(scenario.begin(), scenario.end(), 0);
  for (std::size_t function = 0; function < nodes.size(); ++function) {
    if (options_.memory && changed[function])
      next.memory[previous.nodes[function]] -= problem_.functions[function].memory_bytes;
    if (options_.cpu && changed[function])
      for (std::size_t scenario = 0; scenario < next.cpu.size(); ++scenario)
        next.cpu[scenario][previous.nodes[function]] -= utilization_[scenario][function][previous.nodes[function]];
  }
  for (std::size_t function = 0; function < nodes.size(); ++function) {
    if (!options_.memory || changed[function]) {
      next.memory[nodes[function]] += problem_.functions[function].memory_bytes;
      ++work.memory_functions;
    }
    if (!options_.cpu || changed[function]) {
      for (std::size_t scenario = 0; scenario < next.cpu.size(); ++scenario)
        next.cpu[scenario][nodes[function]] += utilization_[scenario][function][nodes[function]];
      ++work.cpu_functions;
    }
    if (!options_.affinity || changed[function]) {
      next.affinity[function] = affinity_issues(function, nodes[function]);
      ++work.affinity_functions;
    }
    if (!options_.deadline || changed[function]) {
      for (std::size_t scenario = 0; scenario < next.deadlines.size(); ++scenario)
        next.deadlines[scenario][function] = deadline_issues(scenario, function, nodes[function]);
      ++work.deadline_functions;
    }
  }
  for (std::size_t relation = 0; relation < relation_functions_.size(); ++relation) {
    const auto& members = relation_functions_[relation];
    if (!options_.relations || std::any_of(members.begin(), members.end(), [&](const auto function) { return changed[function]; })) {
      next.relations[relation] = relation_issues(relation, nodes);
      ++work.relation_groups;
    }
  }
  next.nodes = nodes;
  return next;
}

MappingValidationReport NonlinkProgram::render(const NonlinkState& state) const {
  std::vector<MappingIssue> issues;
  for (const auto& slot : state.affinity) issues.insert(issues.end(), slot.begin(), slot.end());
  for (std::size_t node = 0; node < problem_.nodes.size(); ++node)
    if (state.memory[node] > problem_.nodes[node].memory_capacity_bytes)
      issues.push_back({MappingIssueCode::MemoryCapacityExceeded, problem_.nodes[node].id, std::nullopt,
                        state.memory[node], problem_.nodes[node].memory_capacity_bytes});
  for (const auto& slot : state.relations) issues.insert(issues.end(), slot.begin(), slot.end());
  for (std::size_t scenario = 0; scenario < problem_.scenarios.size(); ++scenario) {
    for (const auto& slot : state.deadlines[scenario]) issues.insert(issues.end(), slot.begin(), slot.end());
    for (std::size_t node = 0; node < problem_.nodes.size(); ++node)
      if (state.cpu[scenario][node] > problem_.nodes[node].cpu_capacity_microcores)
        issues.push_back({MappingIssueCode::CpuCapacityExceeded, problem_.nodes[node].id, problem_.scenarios[scenario].id,
                          state.cpu[scenario][node], problem_.nodes[node].cpu_capacity_microcores});
  }
  const auto status = issues.empty() ? MappingValidationStatus::Feasible : MappingValidationStatus::InfeasibleMapping;
  return {status, std::move(issues)};
}
}
