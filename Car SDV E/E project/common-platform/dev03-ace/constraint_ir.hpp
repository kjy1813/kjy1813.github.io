#pragma once
#include "ee/mapping.hpp"
#include <cstddef>
#include <vector>

namespace zonalsdv::ee::dev03 {
inline constexpr unsigned route_constraint_ir_version = 2;
enum class ConstraintKind { Cpu, Memory, Bandwidth, Routing, Affinity, Relation, Scenario, Deadline, Objective };
enum class IrResource { Assignment, Route, Scenario, CpuLoad, MemoryLoad, AffinityIssues,
                        RelationIssues, DeadlineIssues, ValidatedRoutes, LinkLoad, ObjectiveValue, Count };
struct ConstraintGroup {
  ConstraintKind kind;
  std::vector<std::size_t> functions;
  std::vector<std::size_t> edges;
  std::vector<IrResource> reads;
  std::vector<IrResource> writes;
};
struct DependencyClosure {
  std::vector<std::size_t> groups;
  std::vector<std::size_t> edges;
  std::vector<IrResource> resources;
};
class ConstraintIR {
 public:
  explicit ConstraintIR(const MappingProblem& problem);
  const std::vector<ConstraintGroup>& groups() const noexcept { return groups_; }
  DependencyClosure closure(const std::vector<std::size_t>& changed_functions,
                            const std::vector<std::size_t>& changed_edges) const;
 private:
  std::vector<ConstraintGroup> groups_;
  std::vector<std::vector<std::size_t>> incident_;
  std::size_t edge_count_{};
};
}
