#include "ee/mapping_objective_fixture.hpp"

#include <algorithm>
#include <cstddef>
#include <tuple>
#include <utility>
#include <vector>

namespace zonalsdv::ee::objective_fixture {
namespace {

std::size_t node_index(const MappingProblem& problem,
                       const std::string& node_id) {
  return static_cast<std::size_t>(
      std::find_if(problem.nodes.begin(), problem.nodes.end(),
                   [&](const auto& node) { return node.id == node_id; }) -
      problem.nodes.begin());
}

std::size_t assigned_node(const MappingProblem& problem,
                          const FunctionMapping& mapping,
                          const std::string& function_id) {
  const auto assignment = std::find_if(
      mapping.assignments.begin(), mapping.assignments.end(),
      [&](const auto& value) { return value.function_id == function_id; });
  return node_index(problem, assignment->node_id);
}

std::uint64_t function_demand(const FunctionSpec& function,
                              const std::string& scenario_id,
                              const std::string& node_id) {
  const auto period = std::find_if(
      function.periods.begin(), function.periods.end(),
      [&](const auto& value) { return value.scenario_id == scenario_id; });
  const auto cost = std::find_if(
      function.cpu_costs.begin(), function.cpu_costs.end(),
      [&](const auto& value) {
        return value.scenario_id == scenario_id && value.node_id == node_id;
      });
  const auto scaled = cost->execution_ns_per_job * cpu_capacity_scale_microcores;
  return scaled / period->period_ns +
         (scaled % period->period_ns != 0 ? 1 : 0);
}

ObjectiveMetrics calculate_metrics(const MappingProblem& problem,
                                   const FunctionMapping& mapping) {
  ObjectiveMetrics metrics;
  for (const auto& scenario : problem.scenarios) {
    std::vector<std::uint64_t> node_load(problem.nodes.size(), 0);
    for (const auto& function : problem.functions) {
      const auto assigned = assigned_node(problem, mapping, function.id);
      node_load[assigned] +=
          function_demand(function, scenario.id, problem.nodes[assigned].id);
    }
    std::uint64_t scenario_peak = 0;
    for (std::size_t index = 0; index < problem.nodes.size(); ++index) {
      const auto& node = problem.nodes[index];
      const auto scaled = node_load[index] * mapping_cost_scale_ppm;
      const auto utilization = scaled / node.cpu_capacity_microcores +
                               (scaled % node.cpu_capacity_microcores != 0 ? 1
                                                                          : 0);
      scenario_peak = std::max(scenario_peak, utilization);
    }
    metrics.scenario_peak_cpu_ppm.push_back(scenario_peak);
    metrics.nominal_peak_sum_ppm += scenario_peak;
    metrics.worst_scenario_peak_ppm =
        std::max(metrics.worst_scenario_peak_ppm, scenario_peak);
  }
  return metrics;
}

}

MappingProblem make_problem() {
  MappingProblem problem;
  problem.scenarios = {{"scenario-1"}, {"scenario-2"}, {"scenario-3"}};
  problem.nodes = {
      {"ecu-1", 1'000'000, 1, {}, {}, "fixture-domain-1"},
      {"ecu-2", 1'000'000, 1, {}, {}, "fixture-domain-2"},
  };
  const std::vector<FunctionPeriod> periods = {
      {"scenario-1", 1'000'000},
      {"scenario-2", 1'000'000},
      {"scenario-3", 1'000'000},
  };
  problem.functions = {
      {"A", 1'000'000, 0, {"ecu-1"}, {}, "", periods,
       {{"scenario-1", "ecu-1", 500'000},
        {"scenario-2", "ecu-1", 450'000},
        {"scenario-3", "ecu-1", 200'000}}},
      {"B", 1'000'000, 0, {"ecu-2"}, {}, "", periods,
       {{"scenario-1", "ecu-2", 200'000},
        {"scenario-2", "ecu-2", 250'000},
        {"scenario-3", "ecu-2", 600'000}}},
      {"X", 1'000'000, 0, {"ecu-1", "ecu-2"}, {}, "", periods,
       {{"scenario-1", "ecu-1", 200'000},
        {"scenario-1", "ecu-2", 200'000},
        {"scenario-2", "ecu-1", 200'000},
        {"scenario-2", "ecu-2", 200'000},
        {"scenario-3", "ecu-1", 300'000},
        {"scenario-3", "ecu-2", 300'000}}},
  };
  return problem;
}

FunctionMapping make_mapping(const std::string& x_node_id) {
  return {{{"A", "ecu-1"}, {"B", "ecu-2"}, {"X", x_node_id}}, {}};
}

ObjectiveEvaluation evaluate_mapping(const FunctionMapping& mapping) {
  const auto problem = make_problem();
  auto validation = validate_mapping(problem, mapping);
  if (!validation.feasible()) {
    return {std::move(validation), std::nullopt};
  }
  return {std::move(validation), calculate_metrics(problem, mapping)};
}

bool objective_less(const ObjectiveKind objective,
                    const ObjectiveMetrics& left,
                    const ObjectiveMetrics& right) noexcept {
  switch (objective) {
    case ObjectiveKind::NominalMeanPeak:
      return std::tie(left.nominal_peak_sum_ppm,
                      left.worst_scenario_peak_ppm) <
             std::tie(right.nominal_peak_sum_ppm,
                      right.worst_scenario_peak_ppm);
    case ObjectiveKind::RobustWorstPeak:
      return std::tie(left.worst_scenario_peak_ppm,
                      left.nominal_peak_sum_ppm) <
             std::tie(right.worst_scenario_peak_ppm,
                      right.nominal_peak_sum_ppm);
  }
  return false;
}

EnumerationResult enumerate(const ObjectiveKind objective) {
  EnumerationResult result;
  result.objective = objective;
  const auto problem = make_problem();
  const auto model_check = validate_mapping(problem, make_mapping("ecu-1"));
  if (model_check.status == MappingValidationStatus::InvalidModel) return result;

  result.status = EnumerationStatus::NoFeasibleMapping;
  const auto& x_nodes = problem.functions.back().allowed_nodes;
  for (const auto& x_node : x_nodes) {
    ++result.assignments_evaluated;
    auto mapping = make_mapping(x_node);
    auto evaluation = evaluate_mapping(mapping);
    if (!evaluation.validation.feasible()) continue;
    ++result.feasible_assignments;
    if (!result.metrics.has_value() ||
        objective_less(objective, *evaluation.metrics, *result.metrics)) {
      result.mapping = std::move(mapping);
      result.metrics = std::move(evaluation.metrics);
    }
  }
  if (result.mapping.has_value()) result.status = EnumerationStatus::Optimal;
  return result;
}

}
