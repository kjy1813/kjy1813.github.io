#include "nonlink.hpp"
#include <algorithm>
#include <set>

namespace zonalsdv::ee::dev03 {
std::vector<MappingIssue> NonlinkProgram::affinity_issues(std::size_t function_index, std::size_t node_index) const {
  const auto& function = problem_.functions[function_index];
  const auto& node = problem_.nodes[node_index];
  std::vector<MappingIssue> issues;
  if (std::find(function.allowed_nodes.begin(), function.allowed_nodes.end(), node.id) == function.allowed_nodes.end())
    issues.push_back({MappingIssueCode::NodeAffinityViolation, function.id, std::nullopt, 0, 0});
  for (const auto& required : function.required_interfaces)
    if (std::find(node.supported_interfaces.begin(), node.supported_interfaces.end(), required) == node.supported_interfaces.end())
      issues.push_back({MappingIssueCode::InterfaceAffinityViolation, function.id, std::nullopt, 0, 0});
  if (!function.io_zone.empty() && std::find(node.supported_io_zones.begin(), node.supported_io_zones.end(), function.io_zone) == node.supported_io_zones.end())
    issues.push_back({MappingIssueCode::IoZoneAffinityViolation, function.id, std::nullopt, 0, 0});
  return issues;
}
std::vector<MappingIssue> NonlinkProgram::deadline_issues(std::size_t scenario, std::size_t function, std::size_t node) const {
  const auto execution = execution_[scenario][function][node];
  const auto& spec = problem_.functions[function];
  if (execution > spec.relative_deadline_ns)
    return {{MappingIssueCode::ExecutionCostExceedsDeadline, spec.id, problem_.scenarios[scenario].id, execution, spec.relative_deadline_ns}};
  return {};
}
std::vector<MappingIssue> NonlinkProgram::relation_issues(std::size_t index, const std::vector<std::size_t>& nodes) const {
  const auto& relation = problem_.relations[index];
  const auto& functions = relation_functions_[index];
  std::vector<MappingIssue> issues;
  if (relation.kind == FunctionRelationKind::ColocateNode) {
    const auto first = nodes[functions.front()];
    for (std::size_t member = 1; member < functions.size(); ++member)
      if (nodes[functions[member]] != first)
        issues.push_back({MappingIssueCode::ColocationViolation, relation.function_ids[member], std::nullopt, nodes[functions[member]], first});
  } else if (relation.kind == FunctionRelationKind::SeparateNode) {
    std::set<std::size_t> seen;
    for (std::size_t member = 0; member < functions.size(); ++member) {
      const auto node = nodes[functions[member]];
      if (!seen.insert(node).second)
        issues.push_back({MappingIssueCode::SeparationViolation, relation.function_ids[member], std::nullopt, node, 0});
    }
  } else if (relation.kind == FunctionRelationKind::SeparateFailureDomain) {
    std::set<std::string> seen;
    for (std::size_t member = 0; member < functions.size(); ++member) {
      const auto& domain = problem_.nodes[nodes[functions[member]]].failure_domain_id;
      if (domain.empty() || !seen.insert(domain).second)
        issues.push_back({MappingIssueCode::FailureDomainViolation, relation.function_ids[member], std::nullopt, 0, 0});
    }
  }
  return issues;
}
}
