#include "mapping_solver_internal.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace zonalsdv::ee::detail {
namespace {

MappingSolverInputValidation invalid(std::string detail) {
  return {MappingSolverInputStatus::UnsupportedNumericRange,
          std::move(detail)};
}

std::uint64_t period_for(const FunctionSpec& function,
                         const std::string& scenario_id) {
  for (const auto& period : function.periods) {
    if (period.scenario_id == scenario_id) return period.period_ns;
  }
  return 0;
}

std::uint64_t cost_for(const FunctionSpec& function,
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
    const auto product = edge.payload_bytes * rate.messages_numerator;
    return product / rate.messages_denominator +
           (product % rate.messages_denominator != 0 ? 1 : 0);
  }
  return 0;
}

bool exceeds_exact_product(const std::uint64_t left,
                           const std::uint64_t right) {
  std::uint64_t product = 0;
  return !checked_multiply(left, right, product) ||
         product > solver_maximum_exact_integer;
}

MappingSolverInputValidation check_hard_coefficients(
    const MappingSolverInput& input) {
  for (const auto& node : input.problem.nodes) {
    if (node.cpu_capacity_microcores > solver_maximum_exact_integer ||
        node.memory_capacity_bytes > solver_maximum_exact_integer ||
        exceeds_exact_product(node.cpu_capacity_microcores,
                              mapping_cost_scale_ppm)) {
      return invalid("node capacity exceeds exact double coefficient range");
    }
  }
  for (const auto& function : input.problem.functions) {
    if (function.memory_bytes > solver_maximum_exact_integer) {
      return invalid("function memory exceeds exact double coefficient range");
    }
    for (const auto& scenario : input.problem.scenarios) {
      const auto period = period_for(function, scenario.id);
      for (const auto& node_id : function.allowed_nodes) {
        const auto execution = cost_for(function, scenario.id, node_id);
        const auto scaled = execution * cpu_capacity_scale_microcores;
        const auto demand = scaled / period + (scaled % period != 0 ? 1 : 0);
        if (demand > solver_maximum_exact_integer ||
            exceeds_exact_product(demand, mapping_cost_scale_ppm)) {
          return invalid("CPU demand exceeds exact double coefficient range");
        }
      }
    }
  }
  for (const auto& link : input.problem.links) {
    if (link.bandwidth_bytes_per_second > solver_maximum_exact_integer) {
      return invalid("link capacity exceeds exact double coefficient range");
    }
  }
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto uses_link = std::any_of(
        input.route_candidates[edge_index].candidates.begin(),
        input.route_candidates[edge_index].candidates.end(),
        [](const auto& candidate) { return !candidate.link_ids.empty(); });
    if (!uses_link) continue;
    for (const auto& scenario : input.problem.scenarios) {
      if (traffic_for(input.problem.edges[edge_index], scenario.id) >
          solver_maximum_exact_integer) {
        return invalid("link traffic exceeds exact double coefficient range");
      }
    }
  }
  return {MappingSolverInputStatus::Ready, {}};
}

MappingSolverInputValidation check_objective_arithmetic(
    const MappingSolverInput& input) {
  std::uint64_t weight_sum = 0;
  for (const auto& weight : input.objective.scenario_weights) {
    if (!checked_add(weight_sum, weight.weight, weight_sum)) {
      return invalid("scenario weight sum overflows uint64");
    }
  }
  std::uint64_t weighted_cpu_bound = 0;
  if (!checked_multiply(weight_sum, mapping_cost_scale_ppm,
                        weighted_cpu_bound)) {
    return invalid("weighted CPU objective arithmetic overflows uint64");
  }
  std::uint64_t objective_denominator = 0;
  if (!checked_multiply(weight_sum, input.objective.cpu_scale_ppm,
                        objective_denominator) ||
      !checked_multiply(objective_denominator,
                        input.objective.traffic_scale_bytes_per_second,
                        objective_denominator)) {
    return invalid("objective denominator overflows uint64");
  }
  std::uint64_t cpu_bound = 0;
  if (!checked_multiply(input.objective.cpu_weight, weight_sum, cpu_bound) ||
      !checked_multiply(cpu_bound, mapping_cost_scale_ppm, cpu_bound) ||
      !checked_multiply(cpu_bound,
                        input.objective.traffic_scale_bytes_per_second,
                        cpu_bound) ||
      cpu_bound > solver_maximum_exact_integer) {
    return invalid("CPU objective exceeds exact double coefficient range");
  }
  std::uint64_t traffic_bound = 0;
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    std::uint64_t maximum = 0;
    for (const auto& candidate : input.route_candidates[edge_index].candidates) {
      std::uint64_t weighted = 0;
      for (std::size_t scenario_index = 0;
           scenario_index < input.problem.scenarios.size(); ++scenario_index) {
        std::uint64_t term = traffic_for(
            input.problem.edges[edge_index],
            input.problem.scenarios[scenario_index].id);
        if (!checked_multiply(term, candidate.link_ids.size(), term) ||
            !checked_multiply(
                term,
                input.objective.scenario_weights[scenario_index].weight,
                term) ||
            !checked_add(weighted, term, weighted)) {
          return invalid("traffic objective arithmetic overflows uint64");
        }
      }
      maximum = std::max(maximum, weighted);
    }
    if (!checked_add(traffic_bound, maximum, traffic_bound)) {
      return invalid("traffic objective arithmetic overflows uint64");
    }
  }
  if (!checked_multiply(traffic_bound, input.objective.traffic_weight,
                        traffic_bound) ||
      !checked_multiply(traffic_bound, input.objective.cpu_scale_ppm,
                        traffic_bound) ||
      traffic_bound > solver_maximum_exact_integer ||
      !checked_add(cpu_bound, traffic_bound, cpu_bound) ||
      cpu_bound > solver_maximum_exact_integer) {
    return invalid("combined objective exceeds exact double coefficient range");
  }
  return {MappingSolverInputStatus::Ready, {}};
}

}

MappingSolverInputValidation validate_solver_numeric_range(
    const MappingSolverInput& input) {
  const auto hard_coefficients = check_hard_coefficients(input);
  if (hard_coefficients.status != MappingSolverInputStatus::Ready) {
    return hard_coefficients;
  }
  return check_objective_arithmetic(input);
}

}
