#include "mapping_solver_internal.hpp"

#include "mapping_cost_internal.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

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

const ScenarioRate* rate_for(const DependencyEdge& edge,
                             const std::string& scenario_id) {
  for (const auto& rate : edge.rates) {
    if (rate.scenario_id == scenario_id) return &rate;
  }
  return nullptr;
}

}

std::optional<MappingSolverObjectiveValue>
evaluate_solver_objective_from_indices(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment_node_indices,
    const std::vector<std::size_t>& route_candidate_indices) {
  if (assignment_node_indices.size() != input.problem.functions.size() ||
      route_candidate_indices.size() != input.problem.edges.size()) {
    return std::nullopt;
  }

  std::vector<std::uint64_t> scenario_peaks;
  std::vector<std::uint64_t> scenario_traffic;
  for (const auto& scenario : input.problem.scenarios) {
    std::vector<std::uint64_t> node_cpu(input.problem.nodes.size(), 0);
    for (std::size_t function_index = 0;
         function_index < input.problem.functions.size(); ++function_index) {
      const auto node_index = assignment_node_indices[function_index];
      if (node_index >= input.problem.nodes.size()) return std::nullopt;
      const auto& function = input.problem.functions[function_index];
      std::uint64_t scaled_execution = 0;
      if (!checked_multiply(
              execution_for(function, scenario.id,
                            input.problem.nodes[node_index].id),
              cpu_capacity_scale_microcores, scaled_execution)) {
        return std::nullopt;
      }
      const auto period = period_for(function, scenario.id);
      if (period == 0) return std::nullopt;
      const auto utilization = ceil_divide(scaled_execution, period);
      if (!checked_add(node_cpu[node_index], utilization,
                       node_cpu[node_index])) {
        return std::nullopt;
      }
    }

    std::uint64_t peak = 0;
    for (std::size_t node_index = 0; node_index < input.problem.nodes.size();
         ++node_index) {
      peak = std::max(peak, normalized_ratio(
                                node_cpu[node_index],
                                input.problem.nodes[node_index]
                                    .cpu_capacity_microcores));
    }
    scenario_peaks.push_back(peak);

    std::uint64_t routed_traffic = 0;
    for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
         ++edge_index) {
      const auto route_index = route_candidate_indices[edge_index];
      const auto& candidates = input.route_candidates[edge_index].candidates;
      if (route_index >= candidates.size()) return std::nullopt;
      const auto* rate = rate_for(input.problem.edges[edge_index], scenario.id);
      if (rate == nullptr || rate->messages_denominator == 0) {
        return std::nullopt;
      }
      std::uint64_t traffic_numerator = 0;
      if (!checked_multiply(input.problem.edges[edge_index].payload_bytes,
                            rate->messages_numerator, traffic_numerator)) {
        return std::nullopt;
      }
      auto traffic = ceil_divide(traffic_numerator, rate->messages_denominator);
      if (!checked_multiply(traffic, candidates[route_index].link_ids.size(),
                            traffic) ||
          !checked_add(routed_traffic, traffic, routed_traffic)) {
        return std::nullopt;
      }
    }
    scenario_traffic.push_back(routed_traffic);
  }

  return compose_solver_objective(input, std::move(scenario_peaks),
                                  std::move(scenario_traffic));
}

}
