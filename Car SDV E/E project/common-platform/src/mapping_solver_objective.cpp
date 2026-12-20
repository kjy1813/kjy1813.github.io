#include "mapping_solver_internal.hpp"

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {

bool checked_add(const std::uint64_t left, const std::uint64_t right,
                 std::uint64_t& result) noexcept {
  if (right > std::numeric_limits<std::uint64_t>::max() - left) return false;
  result = left + right;
  return true;
}

bool checked_multiply(const std::uint64_t left, const std::uint64_t right,
                      std::uint64_t& result) noexcept {
  if (left != 0 && right > std::numeric_limits<std::uint64_t>::max() / left) {
    return false;
  }
  result = left * right;
  return true;
}

std::optional<MappingSolverObjectiveValue> evaluate_solver_objective(
    const MappingSolverInput& input, const FunctionMapping& mapping) {
  const auto evaluation = evaluate_mapping_cost(input.problem, mapping);
  if (!evaluation.validation.feasible() || !evaluation.metrics.has_value()) {
    return std::nullopt;
  }

  std::vector<std::uint64_t> scenario_peaks;
  std::vector<std::uint64_t> scenario_traffic;
  for (std::size_t scenario_index = 0;
       scenario_index < input.problem.scenarios.size(); ++scenario_index) {
    std::uint64_t peak = 0;
    for (const auto& metric : evaluation.metrics->node_cpu) {
      if (metric.scenario_id == input.problem.scenarios[scenario_index].id) {
        peak = std::max(peak, metric.cpu.utilization_ppm);
      }
    }
    const auto& traffic = evaluation.metrics->scenario_headroom[scenario_index];
    if (traffic.routed_link_bytes_overflow) return std::nullopt;
    scenario_peaks.push_back(peak);
    scenario_traffic.push_back(traffic.routed_link_bytes_per_second);
  }
  return compose_solver_objective(input, std::move(scenario_peaks),
                                  std::move(scenario_traffic));
}

std::optional<MappingSolverObjectiveValue> compose_solver_objective(
    const MappingSolverInput& input,
    std::vector<std::uint64_t> scenario_peak_cpu_ppm,
    std::vector<std::uint64_t> scenario_routed_traffic_bytes_per_second) {
  if (scenario_peak_cpu_ppm.size() != input.problem.scenarios.size() ||
      scenario_routed_traffic_bytes_per_second.size() !=
          input.problem.scenarios.size()) {
    return std::nullopt;
  }

  MappingSolverObjectiveValue value;
  value.scenario_peak_cpu_ppm = std::move(scenario_peak_cpu_ppm);
  value.scenario_routed_traffic_bytes_per_second =
      std::move(scenario_routed_traffic_bytes_per_second);
  std::uint64_t weight_sum = 0;
  std::uint64_t weighted_cpu = 0;
  std::uint64_t weighted_traffic = 0;
  std::uint64_t worst_cpu = 0;
  for (std::size_t scenario_index = 0;
       scenario_index < input.problem.scenarios.size(); ++scenario_index) {
    const auto peak = value.scenario_peak_cpu_ppm[scenario_index];
    const auto traffic =
        value.scenario_routed_traffic_bytes_per_second[scenario_index];
    const auto weight = input.objective.scenario_weights[scenario_index].weight;
    std::uint64_t term = 0;
    if (!checked_multiply(peak, weight, term) ||
        !checked_add(weighted_cpu, term, weighted_cpu) ||
        !checked_multiply(traffic, weight, term) ||
        !checked_add(weighted_traffic, term, weighted_traffic) ||
        !checked_add(weight_sum, weight, weight_sum)) {
      return std::nullopt;
    }
    worst_cpu = std::max(worst_cpu, peak);
  }

  std::uint64_t cpu_stat = 0;
  switch (input.objective.kind) {
    case SolverObjectiveKind::NominalWeightedMean:
      cpu_stat = weighted_cpu;
      break;
    case SolverObjectiveKind::RobustWorst:
      if (!checked_multiply(worst_cpu, weight_sum, cpu_stat)) {
        return std::nullopt;
      }
      break;
  }
  std::uint64_t cpu_term = 0;
  std::uint64_t traffic_term = 0;
  if (!checked_multiply(input.objective.cpu_weight, cpu_stat, cpu_term) ||
      !checked_multiply(cpu_term,
                        input.objective.traffic_scale_bytes_per_second,
                        cpu_term) ||
      !checked_multiply(input.objective.traffic_weight, weighted_traffic,
                        traffic_term) ||
      !checked_multiply(traffic_term, input.objective.cpu_scale_ppm,
                        traffic_term) ||
      !checked_add(cpu_term, traffic_term, value.numerator) ||
      !checked_multiply(weight_sum, input.objective.cpu_scale_ppm,
                        value.denominator) ||
      !checked_multiply(value.denominator,
                        input.objective.traffic_scale_bytes_per_second,
                        value.denominator)) {
    return std::nullopt;
  }
  return value;
}

}
