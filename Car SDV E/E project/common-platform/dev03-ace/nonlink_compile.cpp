#include "nonlink.hpp"
#include "mapping_validator_internal.hpp"
#include <algorithm>
#include <limits>

namespace zonalsdv::ee::dev03 {
std::optional<NonlinkProgram> NonlinkProgram::create(const MappingProblem& problem, NonlinkOptions options) {
  NonlinkProgram program(problem, options);
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  constexpr std::size_t maximum_entries = 1'000'000;
  if (problem.nodes.empty() || problem.functions.size() > maximum_entries / problem.nodes.size()) return std::nullopt;
  const auto per_scenario = problem.functions.size() * problem.nodes.size();
  if (per_scenario != 0 && problem.scenarios.size() > maximum_entries / per_scenario) return std::nullopt;
  std::uint64_t total_memory = 0;
  for (const auto& function : problem.functions) {
    if (function.memory_bytes > maximum - total_memory) return std::nullopt;
    total_memory += function.memory_bytes;
  }
  for (const auto& scenario : problem.scenarios) {
    std::vector<std::vector<std::uint64_t>> scenario_utilization, scenario_execution;
    std::uint64_t total_maximum = 0;
    for (const auto& function : problem.functions) {
      const auto period = std::find_if(function.periods.begin(), function.periods.end(),
          [&](const auto& item) { return item.scenario_id == scenario.id; });
      if (period == function.periods.end() || period->period_ns == 0) return std::nullopt;
      std::vector<std::uint64_t> utilization, execution;
      std::uint64_t function_maximum = 0;
      for (const auto& node : problem.nodes) {
        const auto cost = std::find_if(function.cpu_costs.begin(), function.cpu_costs.end(),
            [&](const auto& item) { return item.scenario_id == scenario.id && item.node_id == node.id; });
        const auto amount = cost == function.cpu_costs.end() ? 0 : cost->execution_ns_per_job;
        if (amount > maximum / cpu_capacity_scale_microcores) return std::nullopt;
        const auto scaled = amount * cpu_capacity_scale_microcores;
        const auto load = scaled / period->period_ns + (scaled % period->period_ns != 0 ? 1 : 0);
        function_maximum = std::max(function_maximum, load);
        utilization.push_back(load);
        execution.push_back(amount);
      }
      if (function_maximum > maximum - total_maximum) return std::nullopt;
      total_maximum += function_maximum;
      scenario_utilization.push_back(std::move(utilization));
      scenario_execution.push_back(std::move(execution));
    }
    program.utilization_.push_back(std::move(scenario_utilization));
    program.execution_.push_back(std::move(scenario_execution));
  }
  for (const auto& relation : problem.relations) {
    std::vector<std::size_t> functions;
    for (const auto& id : relation.function_ids) {
      const auto index = detail::find_id_index(problem.functions, id);
      if (index == problem.functions.size()) return std::nullopt;
      functions.push_back(index);
    }
    if (functions.size() < 2) return std::nullopt;
    program.relation_functions_.push_back(std::move(functions));
  }
  return program;
}
}
