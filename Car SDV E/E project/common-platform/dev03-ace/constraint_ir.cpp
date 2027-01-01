#include "constraint_ir.hpp"
#include <algorithm>
#include <array>
#include <numeric>

namespace zonalsdv::ee::dev03 {
ConstraintIR::ConstraintIR(const MappingProblem& problem)
    : incident_(problem.functions.size()), edge_count_(problem.edges.size()) {
  std::vector<std::size_t> functions(problem.functions.size()), edges(problem.edges.size());
  std::iota(functions.begin(), functions.end(), 0);
  std::iota(edges.begin(), edges.end(), 0);
  for (std::size_t edge = 0; edge < problem.edges.size(); ++edge) {
    for (std::size_t function = 0; function < problem.functions.size(); ++function)
      if (problem.edges[edge].source_function_id == problem.functions[function].id ||
          problem.edges[edge].destination_function_id == problem.functions[function].id)
        incident_[function].push_back(edge);
  }
  groups_.push_back({ConstraintKind::Cpu, functions, {}, {IrResource::Assignment, IrResource::Scenario}, {IrResource::CpuLoad}});
  groups_.push_back({ConstraintKind::Memory, functions, {}, {IrResource::Assignment}, {IrResource::MemoryLoad}});
  groups_.push_back({ConstraintKind::Affinity, functions, {}, {IrResource::Assignment}, {IrResource::AffinityIssues}});
  groups_.push_back({ConstraintKind::Relation, functions, {}, {IrResource::Assignment}, {IrResource::RelationIssues}});
  groups_.push_back({ConstraintKind::Deadline, functions, {}, {IrResource::Assignment, IrResource::Scenario}, {IrResource::DeadlineIssues}});
  groups_.push_back({ConstraintKind::Routing, functions, edges, {IrResource::Assignment, IrResource::Route}, {IrResource::ValidatedRoutes}});
  groups_.push_back({ConstraintKind::Bandwidth, functions, edges, {IrResource::ValidatedRoutes, IrResource::Scenario}, {IrResource::LinkLoad}});
  groups_.push_back({ConstraintKind::Scenario, functions, edges, {IrResource::Scenario}, {}});
  groups_.push_back({ConstraintKind::Objective, functions, edges, {IrResource::CpuLoad, IrResource::LinkLoad, IrResource::Scenario}, {IrResource::ObjectiveValue}});
}
DependencyClosure ConstraintIR::closure(const std::vector<std::size_t>& changed_functions,
                                         const std::vector<std::size_t>& changed_edges) const {
  std::vector<bool> affected(edge_count_);
  const bool invalid_function = std::any_of(changed_functions.begin(), changed_functions.end(),
      [&](const auto function) { return function >= incident_.size(); });
  const bool invalid_edge = std::any_of(changed_edges.begin(), changed_edges.end(),
      [&](const auto edge) { return edge >= edge_count_; });
  if (invalid_function || invalid_edge) {
    DependencyClosure all;
    all.groups.resize(groups_.size());
    all.edges.resize(edge_count_);
    std::iota(all.groups.begin(), all.groups.end(), 0);
    std::iota(all.edges.begin(), all.edges.end(), 0);
    for (std::size_t resource = 0; resource < static_cast<std::size_t>(IrResource::Count); ++resource)
      all.resources.push_back(static_cast<IrResource>(resource));
    return all;
  }
  for (const auto edge : changed_edges) if (edge < affected.size()) affected[edge] = true;
  for (const auto function : changed_functions) if (function < incident_.size())
    for (const auto edge : incident_[function]) affected[edge] = true;
  DependencyClosure result;
  for (std::size_t edge = 0; edge < affected.size(); ++edge)
    if (affected[edge]) result.edges.push_back(edge);
  std::array<bool, static_cast<std::size_t>(IrResource::Count)> dirty{};
  dirty[static_cast<std::size_t>(IrResource::Assignment)] = !changed_functions.empty();
  dirty[static_cast<std::size_t>(IrResource::Route)] = !changed_edges.empty();
  std::vector<bool> active(groups_.size());
  bool more = true;
  while (more) {
    more = false;
    for (std::size_t group = 0; group < groups_.size(); ++group) {
    const auto& entry = groups_[group];
    const bool function_hit = std::any_of(changed_functions.begin(), changed_functions.end(), [&](const auto function) {
      return std::find(entry.functions.begin(), entry.functions.end(), function) != entry.functions.end();
    });
    const bool edge_hit = std::any_of(result.edges.begin(), result.edges.end(), [&](const auto edge) {
      return std::find(entry.edges.begin(), entry.edges.end(), edge) != entry.edges.end();
    });
      const bool read_hit = std::any_of(entry.reads.begin(), entry.reads.end(), [&](const auto resource) {
        return dirty[static_cast<std::size_t>(resource)];
      });
      if (!active[group] && (function_hit || edge_hit || read_hit)) {
        active[group] = true;
        for (const auto resource : entry.writes) dirty[static_cast<std::size_t>(resource)] = true;
        more = true;
      }
    }
  }
  for (std::size_t group = 0; group < active.size(); ++group) if (active[group]) result.groups.push_back(group);
  for (std::size_t resource = 0; resource < dirty.size(); ++resource)
    if (dirty[resource]) result.resources.push_back(static_cast<IrResource>(resource));
  return result;
}
}
