#include "ace.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace zonalsdv::ee::dev03 {

Engine::Engine(MappingProblem problem, FunctionMapping initial, Options options)
    : problem_(std::move(problem)), mapping_(std::move(initial)), options_(options),
      report_(validate_mapping(problem_, mapping_)) {
  supported_ = report_.status != MappingValidationStatus::InvalidModel && compile();
  if (supported_) state_ = make_state(mapping_, true);
}

bool Engine::compile() {
  if (!problem_.edges.empty() || !problem_.relations.empty()) return false;
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  cpu_.resize(problem_.scenarios.size());
  for (std::size_t scenario = 0; scenario < problem_.scenarios.size(); ++scenario) {
    std::uint64_t total_maximum = 0;
    auto& contributions = cpu_[scenario];
    for (const auto& function : problem_.functions) {
      if (function.memory_bytes != 0 || !function.required_interfaces.empty() ||
          !function.io_zone.empty()) return false;
      const auto period = std::find_if(function.periods.begin(), function.periods.end(),
          [&](const auto& value) { return value.scenario_id == problem_.scenarios[scenario].id; });
      if (period == function.periods.end() || period->period_ns == 0) return false;
      std::vector<std::uint64_t> per_node;
      std::uint64_t function_maximum = 0;
      for (const auto& node : problem_.nodes) {
        if (std::find(function.allowed_nodes.begin(), function.allowed_nodes.end(), node.id) ==
            function.allowed_nodes.end()) return false;
        const auto cost = std::find_if(function.cpu_costs.begin(), function.cpu_costs.end(),
            [&](const auto& value) { return value.scenario_id == problem_.scenarios[scenario].id && value.node_id == node.id; });
        if (cost == function.cpu_costs.end() || cost->execution_ns_per_job > function.relative_deadline_ns ||
            cost->execution_ns_per_job > maximum / cpu_capacity_scale_microcores) return false;
        const auto scaled = cost->execution_ns_per_job * cpu_capacity_scale_microcores;
        const auto load = scaled / period->period_ns + (scaled % period->period_ns != 0 ? 1 : 0);
        per_node.push_back(load);
        function_maximum = std::max(function_maximum, load);
      }
      if (function_maximum > maximum - total_maximum) return false;
      total_maximum += function_maximum;
      contributions.push_back(std::move(per_node));
    }
  }
  return true;
}

std::optional<Engine::State> Engine::make_state(const FunctionMapping& mapping, bool calculate_loads) const {
  if (mapping.assignments.size() != problem_.functions.size() || !mapping.routes.empty()) return std::nullopt;
  State state;
  state.loads.assign(problem_.scenarios.size(), std::vector<std::uint64_t>(problem_.nodes.size(), 0));
  for (std::size_t function = 0; function < mapping.assignments.size(); ++function) {
    const auto& assignment = mapping.assignments[function];
    if (assignment.function_id != problem_.functions[function].id) return std::nullopt;
    const auto node = std::find_if(problem_.nodes.begin(), problem_.nodes.end(),
        [&](const auto& value) { return value.id == assignment.node_id; });
    if (node == problem_.nodes.end()) return std::nullopt;
    const auto index = static_cast<std::size_t>(node - problem_.nodes.begin());
    state.nodes.push_back(index);
    if (calculate_loads) {
      for (std::size_t scenario = 0; scenario < cpu_.size(); ++scenario)
        state.loads[scenario][index] += cpu_[scenario][function][index];
    }
  }
  return state;
}

MappingValidationReport Engine::render(const Loads& loads) const {
  std::vector<MappingIssue> issues;
  for (std::size_t scenario = 0; scenario < loads.size(); ++scenario) {
    for (std::size_t node = 0; node < problem_.nodes.size(); ++node) {
      if (loads[scenario][node] > problem_.nodes[node].cpu_capacity_microcores)
        issues.push_back({MappingIssueCode::CpuCapacityExceeded, problem_.nodes[node].id,
                          problem_.scenarios[scenario].id, loads[scenario][node],
                          problem_.nodes[node].cpu_capacity_microcores});
    }
  }
  return {issues.empty() ? MappingValidationStatus::Feasible : MappingValidationStatus::InfeasibleMapping,
          std::move(issues)};
}

Result Engine::evaluate(FunctionMapping candidate) {
  auto next = supported_ ? make_state(candidate, false) : std::nullopt;
  auto plan = Plan::FullFallback;
  if (options_.incremental && state_ && next) {
    std::size_t changed = 0;
    for (std::size_t function = 0; function < state_->nodes.size(); ++function)
      changed += state_->nodes[function] != next->nodes[function] ? 1 : 0;
    if (!options_.adaptive || changed <= state_->nodes.size() / 2) {
      next->loads = state_->loads;
      for (std::size_t function = 0; function < state_->nodes.size(); ++function) {
        const auto old_node = state_->nodes[function];
        const auto new_node = next->nodes[function];
        if (old_node == new_node) continue;
        for (std::size_t scenario = 0; scenario < cpu_.size(); ++scenario)
          next->loads[scenario][old_node] -= cpu_[scenario][function][old_node];
      }
      for (std::size_t function = 0; function < state_->nodes.size(); ++function) {
        const auto old_node = state_->nodes[function];
        const auto new_node = next->nodes[function];
        if (old_node == new_node) continue;
        for (std::size_t scenario = 0; scenario < cpu_.size(); ++scenario)
          next->loads[scenario][new_node] += cpu_[scenario][function][new_node];
      }
      plan = Plan::Incremental;
    }
  }
  if (plan == Plan::FullFallback && next) next = make_state(candidate, true);
  auto validation = plan == Plan::Incremental ? render(next->loads)
                                               : validate_mapping(problem_, candidate);
  pending_ = Pending{std::move(candidate), validation, std::move(next)};
  return {std::move(validation), plan};
}

bool Engine::commit() {
  if (!pending_) return false;
  mapping_ = std::move(pending_->mapping);
  report_ = std::move(pending_->report);
  state_ = std::move(pending_->state);
  pending_.reset();
  return true;
}

void Engine::rollback() { pending_.reset(); }
}
