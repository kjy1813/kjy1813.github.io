#include "mapping_solver_incremental_data.hpp"

#include "mapping_cost_internal.hpp"
#include "mapping_solver_internal.hpp"
#include "mapping_validator_internal.hpp"

#include <utility>

namespace zonalsdv::ee::detail {
namespace {

std::uint64_t period_for(const FunctionSpec& function,
                         const std::string& scenario_id) {
  for (const auto& period : function.periods) {
    if (period.scenario_id == scenario_id) return period.period_ns;
  }
  return 0;
}

std::uint64_t execution_for(const FunctionSpec& function,
                            const std::string& scenario_id,
                            const std::string& node_id) {
  for (const auto& cost : function.cpu_costs) {
    if (cost.scenario_id == scenario_id && cost.node_id == node_id) {
      return cost.execution_ns_per_job;
    }
  }
  return 0;
}

std::uint64_t traffic_for(const DependencyEdge& edge,
                          const std::string& scenario_id) {
  for (const auto& rate : edge.rates) {
    if (rate.scenario_id != scenario_id) continue;
    std::uint64_t product = 0;
    if (!checked_multiply(edge.payload_bytes, rate.messages_numerator,
                          product)) {
      return 0;
    }
    return ceil_divide(product, rate.messages_denominator);
  }
  return 0;
}

}

void build_incremental_objective_contributions(
    const MappingSolverInput& input,
    std::vector<std::vector<std::vector<std::uint64_t>>>& function_cpu,
    std::vector<std::vector<std::uint64_t>>& edge_traffic,
    std::vector<std::vector<std::vector<std::size_t>>>& route_links) {
  for (const auto& function : input.problem.functions) {
    std::vector<std::vector<std::uint64_t>> scenarios;
    for (const auto& scenario : input.problem.scenarios) {
      std::vector<std::uint64_t> nodes;
      for (const auto& node : input.problem.nodes) {
        const auto scaled = execution_for(function, scenario.id, node.id) *
                            cpu_capacity_scale_microcores;
        nodes.push_back(
            ceil_divide(scaled, period_for(function, scenario.id)));
      }
      scenarios.push_back(std::move(nodes));
    }
    function_cpu.push_back(std::move(scenarios));
  }
  for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
    std::vector<std::uint64_t> scenarios;
    for (const auto& scenario : input.problem.scenarios) {
      scenarios.push_back(traffic_for(input.problem.edges[edge], scenario.id));
    }
    edge_traffic.push_back(std::move(scenarios));
    std::vector<std::vector<std::size_t>> candidates;
    for (const auto& route : input.route_candidates[edge].candidates) {
      std::vector<std::size_t> links;
      for (const auto& link_id : route.link_ids) {
        links.push_back(find_id_index(input.problem.links, link_id));
      }
      candidates.push_back(std::move(links));
    }
    route_links.push_back(std::move(candidates));
  }
}

}
