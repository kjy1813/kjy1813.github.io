#pragma once

#include "ee/mapping_solver.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

namespace zonalsdv::ee::detail {

class CfgrCpuDependencyState {
 public:
  static std::optional<CfgrCpuDependencyState> create(
      const MappingSolverInput& input, const std::vector<std::size_t>& assignment,
      const std::uint64_t candidate_budget) {
    const auto& problem = input.problem;
    if (problem.scenarios.size() != 1 || !problem.edges.empty() ||
        !problem.relations.empty() || assignment.size() != problem.functions.size() ||
        problem.functions.size() <= 4 || problem.nodes.empty() || candidate_budget == 0 ||
        problem.nodes.size() > 65'536 / problem.functions.size()) return std::nullopt;
    const auto setup_work = problem.functions.size() * problem.nodes.size();
    const auto amortized_setup = setup_work / candidate_budget +
        (setup_work % candidate_budget != 0 ? 1 : 0);
    CfgrCpuDependencyState state(input, assignment, amortized_setup);
    std::uint64_t total_maximum = 0;
    const auto& scenario = problem.scenarios.front();
    for (std::size_t function = 0; function < problem.functions.size(); ++function) {
      const auto& spec = problem.functions[function];
      if (spec.memory_bytes != 0 || !spec.required_interfaces.empty() ||
          !spec.io_zone.empty() || spec.periods.size() != 1 ||
          spec.periods.front().scenario_id != scenario.id || spec.periods.front().period_ns == 0 ||
          assignment[function] >= problem.nodes.size()) return std::nullopt;
      std::uint64_t maximum = 0;
      for (std::size_t node = 0; node < problem.nodes.size(); ++node) {
        const auto& node_id = problem.nodes[node].id;
        if (std::find(spec.allowed_nodes.begin(), spec.allowed_nodes.end(), node_id) ==
            spec.allowed_nodes.end()) continue;
        const auto found = std::find_if(spec.cpu_costs.begin(), spec.cpu_costs.end(),
            [&](const auto& cost) { return cost.scenario_id == scenario.id && cost.node_id == node_id; });
        if (found == spec.cpu_costs.end() || found->execution_ns_per_job > spec.relative_deadline_ns ||
            found->execution_ns_per_job > std::numeric_limits<std::uint64_t>::max() /
                                              cpu_capacity_scale_microcores) return std::nullopt;
        const auto scaled = found->execution_ns_per_job * cpu_capacity_scale_microcores;
        const auto period = spec.periods.front().period_ns;
        const auto utilization = scaled / period + (scaled % period != 0 ? 1 : 0);
        state.contributions_[function][node] = utilization;
        maximum = std::max(maximum, utilization);
      }
      if (!state.contributions_[function][assignment[function]].has_value() ||
          maximum > std::numeric_limits<std::uint64_t>::max() - total_maximum) return std::nullopt;
      total_maximum += maximum;
      state.loads_[assignment[function]] += *state.contributions_[function][assignment[function]];
    }
    return state;
  }

  bool belongs_to(const MappingSolverInput& input) const { return &input_ == &input; }

  std::optional<MappingValidationReport> evaluate(
      const std::vector<std::size_t>& assignment,
      const std::vector<std::size_t>& routes) const {
    if (!routes.empty() || assignment.size() != assignment_.size()) return std::nullopt;
    std::size_t changed = assignment.size();
    for (std::size_t function = 0; function < assignment.size(); ++function) {
      if (assignment[function] == assignment_[function]) continue;
      if (changed != assignment.size() || assignment[function] >= input_.problem.nodes.size() ||
          !contributions_[function][assignment[function]].has_value()) return std::nullopt;
      changed = function;
    }
    if (changed == assignment.size()) return std::nullopt;
    const auto dependency_work = assignment.size() + 2 * loads_.size() + 2 + amortized_setup_;
    const auto full_work = 2 * assignment.size() + 2 * loads_.size();
    if (dependency_work >= full_work) return std::nullopt;
    auto loads = loads_;
    loads[assignment_[changed]] -= *contributions_[changed][assignment_[changed]];
    loads[assignment[changed]] += *contributions_[changed][assignment[changed]];
    std::vector<MappingIssue> issues;
    for (std::size_t node = 0; node < loads.size(); ++node) {
      const auto& spec = input_.problem.nodes[node];
      if (loads[node] > spec.cpu_capacity_microcores) {
        issues.push_back({MappingIssueCode::CpuCapacityExceeded, spec.id,
                          input_.problem.scenarios.front().id, loads[node],
                          spec.cpu_capacity_microcores});
      }
    }
    return MappingValidationReport{issues.empty() ? MappingValidationStatus::Feasible
                                                   : MappingValidationStatus::InfeasibleMapping,
                                   std::move(issues)};
  }

 private:
  CfgrCpuDependencyState(const MappingSolverInput& input,
                         const std::vector<std::size_t>& assignment,
                         const std::size_t amortized_setup)
      : input_(input), assignment_(assignment),
        contributions_(input.problem.functions.size(),
                       std::vector<std::optional<std::uint64_t>>(input.problem.nodes.size())),
        loads_(input.problem.nodes.size()), amortized_setup_(amortized_setup) {}

  const MappingSolverInput& input_;
  std::vector<std::size_t> assignment_;
  std::vector<std::vector<std::optional<std::uint64_t>>> contributions_;
  std::vector<std::uint64_t> loads_;
  std::size_t amortized_setup_{};
};

}
