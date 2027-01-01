#include "mapping_greedy_equivalence.hpp"

#include <cstddef>

namespace zonalsdv::ee::greedy_comparison::detail {
namespace {

bool same_capacity(const CapacityMetric& left, const CapacityMetric& right) {
  return left.observed_value == right.observed_value &&
         left.capacity_value == right.capacity_value &&
         left.utilization_ppm == right.utilization_ppm &&
         left.observed_value_overflow == right.observed_value_overflow &&
         left.headroom_value == right.headroom_value &&
         left.headroom_ppm == right.headroom_ppm;
}

template <typename Value, typename Equal>
bool same_vector(const std::vector<Value>& left,
                 const std::vector<Value>& right, Equal equal) {
  if (left.size() != right.size()) return false;
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (!equal(left[index], right[index])) return false;
  }
  return true;
}

bool same_issue(const MappingIssue& left, const MappingIssue& right) {
  return left.code == right.code && left.subject_id == right.subject_id &&
         left.scenario_id == right.scenario_id &&
         left.observed_value == right.observed_value &&
         left.limit_value == right.limit_value;
}

}

bool same_assignments(const FunctionMapping& left,
                      const FunctionMapping& right) {
  return same_vector(left.assignments, right.assignments,
                     [](const FunctionAssignment& first,
                        const FunctionAssignment& second) {
                       return first.function_id == second.function_id &&
                              first.node_id == second.node_id;
                     });
}

bool same_routes(const FunctionMapping& left, const FunctionMapping& right) {
  return same_vector(left.routes, right.routes,
                     [](const EdgeRoute& first, const EdgeRoute& second) {
                       return first.edge_id == second.edge_id &&
                              first.link_ids == second.link_ids;
                     });
}

bool same_validation(const std::optional<MappingValidationReport>& left,
                     const std::optional<MappingValidationReport>& right) {
  if (left.has_value() != right.has_value()) return false;
  return !left.has_value() ||
         (left->status == right->status &&
          same_vector(left->issues, right->issues, same_issue));
}

bool same_cost(const std::optional<MappingCost>& left,
               const std::optional<MappingCost>& right) {
  if (left.has_value() != right.has_value()) return false;
  return !left.has_value() ||
         (left->worst_cpu_utilization_ppm ==
              right->worst_cpu_utilization_ppm &&
          left->worst_memory_utilization_ppm ==
              right->worst_memory_utilization_ppm &&
          left->worst_link_utilization_ppm ==
              right->worst_link_utilization_ppm &&
          left->aggregate_routed_traffic_utilization_ppm ==
              right->aggregate_routed_traffic_utilization_ppm);
}

bool same_metrics(const std::optional<MappingMetrics>& left,
                  const std::optional<MappingMetrics>& right) {
  if (left.has_value() != right.has_value()) return false;
  if (!left.has_value()) return true;
  const auto cpu_equal = [](const NodeScenarioCpuMetric& first,
                            const NodeScenarioCpuMetric& second) {
    return first.scenario_id == second.scenario_id &&
           first.node_id == second.node_id &&
           same_capacity(first.cpu, second.cpu);
  };
  const auto memory_equal = [](const NodeMemoryMetric& first,
                               const NodeMemoryMetric& second) {
    return first.node_id == second.node_id &&
           same_capacity(first.memory, second.memory);
  };
  const auto link_equal = [](const LinkScenarioTrafficMetric& first,
                             const LinkScenarioTrafficMetric& second) {
    return first.scenario_id == second.scenario_id &&
           first.link_id == second.link_id &&
           same_capacity(first.traffic, second.traffic);
  };
  const auto edge_equal = [](const EdgeScenarioTrafficMetric& first,
                             const EdgeScenarioTrafficMetric& second) {
    return first.scenario_id == second.scenario_id &&
           first.edge_id == second.edge_id &&
           first.source_node_id == second.source_node_id &&
           first.destination_node_id == second.destination_node_id &&
           first.payload_demand_bytes_per_second ==
               second.payload_demand_bytes_per_second &&
           first.inter_node_bytes_per_second ==
               second.inter_node_bytes_per_second &&
           first.routed_link_bytes_per_second ==
               second.routed_link_bytes_per_second &&
           first.route_hop_count == second.route_hop_count &&
           first.routed_link_bytes_overflow ==
               second.routed_link_bytes_overflow;
  };
  const auto headroom_equal = [](const ScenarioHeadroomMetric& first,
                                 const ScenarioHeadroomMetric& second) {
    return first.scenario_id == second.scenario_id &&
           first.minimum_cpu_headroom_ppm ==
               second.minimum_cpu_headroom_ppm &&
           first.minimum_memory_headroom_ppm ==
               second.minimum_memory_headroom_ppm &&
           first.minimum_link_headroom_ppm ==
               second.minimum_link_headroom_ppm &&
           first.minimum_resource_headroom_ppm ==
               second.minimum_resource_headroom_ppm &&
           first.inter_node_bytes_per_second ==
               second.inter_node_bytes_per_second &&
           first.routed_link_bytes_per_second ==
               second.routed_link_bytes_per_second &&
           first.inter_node_bytes_overflow ==
               second.inter_node_bytes_overflow &&
           first.routed_link_bytes_overflow ==
               second.routed_link_bytes_overflow;
  };
  return same_vector(left->node_cpu, right->node_cpu, cpu_equal) &&
         same_vector(left->node_memory, right->node_memory, memory_equal) &&
         same_vector(left->link_traffic, right->link_traffic, link_equal) &&
         same_vector(left->edge_traffic, right->edge_traffic, edge_equal) &&
         same_vector(left->scenario_headroom, right->scenario_headroom,
                     headroom_equal);
}

}
