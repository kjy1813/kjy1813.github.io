#include "mapping_cost_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <tuple>
#include <vector>

namespace zonalsdv::ee {
namespace {

std::size_t assigned_node(const MappingProblem& problem,
                          const FunctionMapping& mapping,
                          const std::size_t function_index) {
  for (const auto& assignment : mapping.assignments) {
    if (assignment.function_id == problem.functions[function_index].id) {
      return detail::find_id_index(problem.nodes, assignment.node_id);
    }
  }
  return problem.nodes.size();
}

const EdgeRoute& edge_route(const FunctionMapping& mapping,
                            const std::string& edge_id) {
  for (const auto& route : mapping.routes) {
    if (route.edge_id == edge_id) return route;
  }
  return mapping.routes.front();
}

std::optional<std::int64_t> minimum_headroom(
    const std::vector<CapacityMetric>& capacities) {
  if (capacities.empty()) return std::nullopt;
  auto minimum = std::numeric_limits<std::int64_t>::max();
  for (const auto& capacity : capacities) {
    if (!capacity.headroom_ppm.has_value()) return std::nullopt;
    minimum = std::min(minimum, *capacity.headroom_ppm);
  }
  return minimum;
}

std::optional<std::int64_t> minimum_resource_headroom(
    const std::optional<std::int64_t> cpu,
    const std::optional<std::int64_t> memory,
    const std::optional<std::int64_t> link, const bool has_links) {
  if (!cpu.has_value() || !memory.has_value() ||
      (has_links && !link.has_value())) {
    return std::nullopt;
  }
  auto minimum = std::min(*cpu, *memory);
  if (has_links) minimum = std::min(minimum, *link);
  return minimum;
}

}

bool mapping_cost_less(const MappingCost& left,
                       const MappingCost& right) noexcept {
  return std::tie(left.worst_cpu_utilization_ppm,
                  left.worst_memory_utilization_ppm,
                  left.worst_link_utilization_ppm,
                  left.aggregate_routed_traffic_utilization_ppm) <
         std::tie(right.worst_cpu_utilization_ppm,
                  right.worst_memory_utilization_ppm,
                  right.worst_link_utilization_ppm,
                  right.aggregate_routed_traffic_utilization_ppm);
}

MappingEvaluation evaluate_mapping_cost(const MappingProblem& problem,
                                        const FunctionMapping& mapping) {
  auto validation = validate_mapping(problem, mapping);
  if (validation.status == MappingValidationStatus::InvalidModel ||
      validation.status == MappingValidationStatus::InvalidMapping) {
    return {std::move(validation), std::nullopt, std::nullopt};
  }

  MappingCost cost;
  MappingMetrics metrics;
  std::vector<std::size_t> node_by_function(problem.functions.size());
  std::vector<std::uint64_t> memory_load(problem.nodes.size(), 0);
  std::vector<bool> memory_overflow(problem.nodes.size(), false);
  for (std::size_t function_index = 0; function_index < problem.functions.size();
       ++function_index) {
    const auto node_index = assigned_node(problem, mapping, function_index);
    node_by_function[function_index] = node_index;
    memory_overflow[node_index] =
        detail::saturating_add_with_overflow(
            memory_load[node_index],
            problem.functions[function_index].memory_bytes) ||
        memory_overflow[node_index];
  }

  std::vector<CapacityMetric> memory_capacities;
  for (std::size_t node_index = 0; node_index < problem.nodes.size();
       ++node_index) {
    const auto& node = problem.nodes[node_index];
    auto metric = detail::make_capacity_metric(
        memory_load[node_index], node.memory_capacity_bytes,
        memory_overflow[node_index]);
    cost.worst_memory_utilization_ppm =
        std::max(cost.worst_memory_utilization_ppm, metric.utilization_ppm);
    memory_capacities.push_back(metric);
    metrics.node_memory.push_back({node.id, std::move(metric)});
  }
  const auto minimum_memory_headroom = minimum_headroom(memory_capacities);

  std::uint64_t aggregate_traffic = 0;
  std::uint64_t aggregate_link_capacity = 0;
  for (const auto& scenario : problem.scenarios) {
    std::vector<std::uint64_t> cpu_load(problem.nodes.size(), 0);
    std::vector<bool> cpu_overflow(problem.nodes.size(), false);
    for (std::size_t function_index = 0;
         function_index < problem.functions.size(); ++function_index) {
      const auto& function = problem.functions[function_index];
      const auto node_index = node_by_function[function_index];
      const auto& node = problem.nodes[node_index];
      std::uint64_t period_ns = 0;
      std::uint64_t execution_ns = 0;
      for (const auto& period : function.periods) {
        if (period.scenario_id == scenario.id) period_ns = period.period_ns;
      }
      for (const auto& function_cost : function.cpu_costs) {
        if (function_cost.scenario_id == scenario.id &&
            function_cost.node_id == node.id) {
          execution_ns = function_cost.execution_ns_per_job;
        }
      }
      const auto utilization = detail::ceil_divide(
          execution_ns * cpu_capacity_scale_microcores, period_ns);
      cpu_overflow[node_index] = detail::saturating_add_with_overflow(
                                     cpu_load[node_index], utilization) ||
                                 cpu_overflow[node_index];
    }

    std::vector<CapacityMetric> cpu_capacities;
    for (std::size_t node_index = 0; node_index < problem.nodes.size();
         ++node_index) {
      const auto& node = problem.nodes[node_index];
      auto metric = detail::make_capacity_metric(
          cpu_load[node_index], node.cpu_capacity_microcores,
          cpu_overflow[node_index]);
      cost.worst_cpu_utilization_ppm =
          std::max(cost.worst_cpu_utilization_ppm, metric.utilization_ppm);
      cpu_capacities.push_back(metric);
      metrics.node_cpu.push_back({scenario.id, node.id, std::move(metric)});
    }

    std::vector<std::uint64_t> link_load(problem.links.size(), 0);
    std::vector<bool> link_overflow(problem.links.size(), false);
    std::uint64_t scenario_inter_node_traffic = 0;
    std::uint64_t scenario_routed_link_traffic = 0;
    bool scenario_inter_node_overflow = false;
    bool scenario_routed_link_overflow = false;
    for (std::size_t edge_index = 0; edge_index < problem.edges.size();
         ++edge_index) {
      const auto& edge = problem.edges[edge_index];
      const auto source = detail::find_id_index(problem.functions,
                                                edge.source_function_id);
      const auto destination = detail::find_id_index(
          problem.functions, edge.destination_function_id);
      const auto source_node = node_by_function[source];
      const auto destination_node = node_by_function[destination];
      const ScenarioRate* rate = nullptr;
      for (const auto& candidate : edge.rates) {
        if (candidate.scenario_id == scenario.id) rate = &candidate;
      }
      const auto traffic = detail::ceil_divide(
          edge.payload_bytes * rate->messages_numerator,
          rate->messages_denominator);
      const auto& route = edge_route(mapping, edge.id);
      const auto inter_node_traffic =
          source_node == destination_node ? 0 : traffic;
      scenario_inter_node_overflow = detail::saturating_add_with_overflow(
                                         scenario_inter_node_traffic,
                                         inter_node_traffic) ||
                                     scenario_inter_node_overflow;

      std::uint64_t edge_routed_link_traffic = 0;
      bool edge_routed_link_overflow = false;
      for (const auto& link_id : route.link_ids) {
        const auto link_index = detail::find_id_index(problem.links, link_id);
        link_overflow[link_index] = detail::saturating_add_with_overflow(
                                        link_load[link_index], traffic) ||
                                    link_overflow[link_index];
        edge_routed_link_overflow = detail::saturating_add_with_overflow(
                                        edge_routed_link_traffic, traffic) ||
                                    edge_routed_link_overflow;
        scenario_routed_link_overflow = detail::saturating_add_with_overflow(
                                            scenario_routed_link_traffic,
                                            traffic) ||
                                        scenario_routed_link_overflow;
        detail::saturating_add(aggregate_traffic, traffic);
      }
      metrics.edge_traffic.push_back(
          {scenario.id,
           edge.id,
           problem.nodes[source_node].id,
           problem.nodes[destination_node].id,
           traffic,
           inter_node_traffic,
           edge_routed_link_traffic,
           route.link_ids.size(),
           edge_routed_link_overflow});
    }

    std::vector<CapacityMetric> link_capacities;
    for (std::size_t link_index = 0; link_index < problem.links.size();
         ++link_index) {
      const auto& link = problem.links[link_index];
      auto metric = detail::make_capacity_metric(
          link_load[link_index], link.bandwidth_bytes_per_second,
          link_overflow[link_index]);
      cost.worst_link_utilization_ppm =
          std::max(cost.worst_link_utilization_ppm, metric.utilization_ppm);
      link_capacities.push_back(metric);
      metrics.link_traffic.push_back(
          {scenario.id, link.id, std::move(metric)});
      detail::saturating_add(aggregate_link_capacity,
                             link.bandwidth_bytes_per_second);
    }

    const auto minimum_cpu_headroom = minimum_headroom(cpu_capacities);
    const auto minimum_link_headroom = minimum_headroom(link_capacities);
    metrics.scenario_headroom.push_back(
        {scenario.id,
         minimum_cpu_headroom,
         minimum_memory_headroom,
         minimum_link_headroom,
         minimum_resource_headroom(minimum_cpu_headroom,
                                   minimum_memory_headroom,
                                   minimum_link_headroom,
                                   !problem.links.empty()),
         scenario_inter_node_traffic,
         scenario_routed_link_traffic,
         scenario_inter_node_overflow,
         scenario_routed_link_overflow});
  }
  cost.aggregate_routed_traffic_utilization_ppm =
      detail::normalized_ratio(aggregate_traffic, aggregate_link_capacity);
  return {std::move(validation), cost, std::move(metrics)};
}

}
