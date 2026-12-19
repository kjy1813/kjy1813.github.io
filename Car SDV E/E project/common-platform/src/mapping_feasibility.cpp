#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace zonalsdv::ee::detail {

void validate_feasibility(ValidationContext& context) {
  std::vector<std::uint64_t> memory_load(context.problem.nodes.size(), 0);
  std::vector<bool> memory_overflow(context.problem.nodes.size(), false);
  for (std::size_t function_index = 0;
       function_index < context.problem.functions.size(); ++function_index) {
    if (!context.node_by_function[function_index].has_value()) continue;
    const auto& function = context.problem.functions[function_index];
    const auto node_index = *context.node_by_function[function_index];
    const auto& node = context.problem.nodes[node_index];
    if (std::find(function.allowed_nodes.begin(), function.allowed_nodes.end(),
                  node.id) == function.allowed_nodes.end()) {
      add_issue(context.feasibility_issues,
                {MappingIssueCode::NodeAffinityViolation, function.id,
                 std::nullopt, 0, 0});
    }
    for (const auto& interface_id : function.required_interfaces) {
      if (std::find(node.supported_interfaces.begin(),
                    node.supported_interfaces.end(), interface_id) ==
          node.supported_interfaces.end()) {
        add_issue(context.feasibility_issues,
                  {MappingIssueCode::InterfaceAffinityViolation, function.id,
                   std::nullopt, 0, 0});
      }
    }
    if (!function.io_zone.empty() &&
        std::find(node.supported_io_zones.begin(), node.supported_io_zones.end(),
                  function.io_zone) == node.supported_io_zones.end()) {
      add_issue(context.feasibility_issues,
                {MappingIssueCode::IoZoneAffinityViolation, function.id,
                 std::nullopt, 0, 0});
    }
    if (function.memory_bytes >
        std::numeric_limits<std::uint64_t>::max() - memory_load[node_index]) {
      memory_load[node_index] = std::numeric_limits<std::uint64_t>::max();
      memory_overflow[node_index] = true;
      add_issue(context.feasibility_issues,
                {MappingIssueCode::MemoryCapacityExceeded, node.id,
                 std::nullopt, memory_load[node_index], node.memory_capacity_bytes});
    } else {
      memory_load[node_index] += function.memory_bytes;
    }
  }
  for (std::size_t node_index = 0; node_index < context.problem.nodes.size();
       ++node_index) {
    const auto& node = context.problem.nodes[node_index];
    if (!memory_overflow[node_index] &&
        memory_load[node_index] > node.memory_capacity_bytes) {
      add_issue(context.feasibility_issues,
                {MappingIssueCode::MemoryCapacityExceeded, node.id,
                 std::nullopt, memory_load[node_index], node.memory_capacity_bytes});
    }
  }

  for (const auto& relation : context.problem.relations) {
    if (relation.kind == FunctionRelationKind::ColocateNode) {
      const auto first_index = find_id_index(context.problem.functions,
                                             relation.function_ids.front());
      const auto first_node = *context.node_by_function[first_index];
      for (std::size_t member_index = 1;
           member_index < relation.function_ids.size(); ++member_index) {
        const auto function_index = find_id_index(
            context.problem.functions, relation.function_ids[member_index]);
        if (*context.node_by_function[function_index] != first_node) {
          add_issue(context.feasibility_issues,
                    {MappingIssueCode::ColocationViolation,
                     relation.function_ids[member_index], std::nullopt,
                     *context.node_by_function[function_index], first_node});
        }
      }
    } else if (relation.kind == FunctionRelationKind::SeparateNode) {
      std::set<std::size_t> assigned_nodes;
      for (const auto& function_id : relation.function_ids) {
        const auto function_index = find_id_index(context.problem.functions,
                                                  function_id);
        const auto node_index = *context.node_by_function[function_index];
        if (!assigned_nodes.insert(node_index).second) {
          add_issue(context.feasibility_issues,
                    {MappingIssueCode::SeparationViolation, function_id,
                     std::nullopt, node_index, 0});
        }
      }
    } else if (relation.kind == FunctionRelationKind::SeparateFailureDomain) {
      std::set<std::string> domains;
      for (const auto& function_id : relation.function_ids) {
        const auto function_index = find_id_index(context.problem.functions,
                                                  function_id);
        const auto node_index = *context.node_by_function[function_index];
        const auto& domain = context.problem.nodes[node_index].failure_domain_id;
        if (domain.empty() || !domains.insert(domain).second) {
          add_issue(context.feasibility_issues,
                    {MappingIssueCode::FailureDomainViolation, function_id,
                     std::nullopt, 0, 0});
        }
      }
    }
  }

  for (const auto& scenario : context.problem.scenarios) {
    std::vector<std::uint64_t> cpu_load(context.problem.nodes.size(), 0);
    std::vector<bool> cpu_overflow(context.problem.nodes.size(), false);
    for (std::size_t function_index = 0;
         function_index < context.problem.functions.size(); ++function_index) {
      if (!context.node_by_function[function_index].has_value()) continue;
      const auto& function = context.problem.functions[function_index];
      const auto node_index = *context.node_by_function[function_index];
      const auto& node = context.problem.nodes[node_index];
      std::uint64_t period_ns = 0;
      for (const auto& period : function.periods) {
        if (period.scenario_id == scenario.id) period_ns = period.period_ns;
      }
      std::uint64_t execution_ns = 0;
      for (const auto& cost : function.cpu_costs) {
        if (cost.scenario_id == scenario.id && cost.node_id == node.id) {
          execution_ns = cost.execution_ns_per_job;
        }
      }
      if (execution_ns > function.relative_deadline_ns) {
        add_issue(context.feasibility_issues,
                  {MappingIssueCode::ExecutionCostExceedsDeadline, function.id,
                   scenario.id, execution_ns, function.relative_deadline_ns});
      }
      const auto scaled_execution =
          execution_ns * cpu_capacity_scale_microcores;
      const auto quotient = scaled_execution / period_ns;
      const auto utilization = quotient + (scaled_execution % period_ns != 0 ? 1 : 0);
      if (utilization > std::numeric_limits<std::uint64_t>::max() -
                            cpu_load[node_index]) {
        cpu_load[node_index] = std::numeric_limits<std::uint64_t>::max();
        cpu_overflow[node_index] = true;
      } else {
        cpu_load[node_index] += utilization;
      }
    }
    for (std::size_t node_index = 0; node_index < context.problem.nodes.size();
         ++node_index) {
      const auto& node = context.problem.nodes[node_index];
      if (cpu_overflow[node_index] ||
          cpu_load[node_index] > node.cpu_capacity_microcores) {
        add_issue(context.feasibility_issues,
                  {MappingIssueCode::CpuCapacityExceeded, node.id, scenario.id,
                   cpu_load[node_index], node.cpu_capacity_microcores});
      }
    }

    std::vector<std::uint64_t> link_load(context.problem.links.size(), 0);
    std::vector<bool> link_overflow(context.problem.links.size(), false);
    for (std::size_t edge_index = 0; edge_index < context.problem.edges.size();
         ++edge_index) {
      const auto& edge = context.problem.edges[edge_index];
      const auto source_function = find_id_index(context.problem.functions,
                                                 edge.source_function_id);
      const auto destination_function = find_id_index(
          context.problem.functions, edge.destination_function_id);
      const auto source_node = *context.node_by_function[source_function];
      const auto destination_node = *context.node_by_function[destination_function];
      if (source_node == destination_node) continue;

      const ScenarioRate* scenario_rate = nullptr;
      for (const auto& rate : edge.rates) {
        if (rate.scenario_id == scenario.id) scenario_rate = &rate;
      }
      const auto product = edge.payload_bytes * scenario_rate->messages_numerator;
      const auto traffic = product / scenario_rate->messages_denominator +
                           (product % scenario_rate->messages_denominator != 0 ? 1 : 0);
      const auto* route = context.route_by_edge[edge_index];
      for (const auto& link_id : route->link_ids) {
        const auto link_index = find_id_index(context.problem.links, link_id);
        if (traffic > std::numeric_limits<std::uint64_t>::max() -
                          link_load[link_index]) {
          link_load[link_index] = std::numeric_limits<std::uint64_t>::max();
          link_overflow[link_index] = true;
        } else {
          link_load[link_index] += traffic;
        }
      }
    }
    for (std::size_t link_index = 0; link_index < context.problem.links.size();
         ++link_index) {
      const auto& link = context.problem.links[link_index];
      if (link_overflow[link_index] ||
          link_load[link_index] > link.bandwidth_bytes_per_second) {
        add_issue(context.feasibility_issues,
                  {MappingIssueCode::LinkBandwidthExceeded, link.id,
                   scenario.id, link_load[link_index],
                   link.bandwidth_bytes_per_second});
      }
    }
  }
}

}
