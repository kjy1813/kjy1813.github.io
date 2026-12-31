#include "mapping_solver_incremental_objective.hpp"

#include "mapping_cost_internal.hpp"
#include "mapping_solver_incremental_data.hpp"
#include "mapping_solver_internal.hpp"
#include "mapping_solver_search_internal.hpp"

#include <set>
#include <utility>

namespace zonalsdv::ee::detail {
struct IncrementalObjectiveState::Impl {
  const MappingSolverInput& input;
  std::vector<std::size_t> assignments;
  std::vector<std::size_t> routes;
  std::vector<std::vector<std::vector<std::uint64_t>>> function_cpu;
  std::vector<std::vector<std::uint64_t>> edge_traffic;
  std::vector<std::vector<std::vector<std::size_t>>> route_links;
  std::vector<std::vector<std::uint64_t>> node_load;
  std::vector<std::multiset<std::uint64_t>> node_ratios;
  std::vector<std::vector<std::uint64_t>> link_load;
  std::vector<std::uint64_t> routed_traffic;
  MappingSolverObjectiveValue value;
  bool fail_next_refresh{};

  Impl(const MappingSolverInput& source,
       std::vector<std::size_t> initial_assignments,
       std::vector<std::size_t> initial_routes)
      : input(source),
        assignments(std::move(initial_assignments)),
        routes(std::move(initial_routes)),
        node_load(source.problem.scenarios.size(),
                  std::vector<std::uint64_t>(source.problem.nodes.size())),
        node_ratios(source.problem.scenarios.size()),
        link_load(source.problem.scenarios.size(),
                  std::vector<std::uint64_t>(source.problem.links.size())),
        routed_traffic(source.problem.scenarios.size()) {
    build_incremental_objective_contributions(
        input, function_cpu, edge_traffic, route_links);
    add_initial_loads();
    refresh_value();
  }

  void add_initial_loads() {
    for (std::size_t function = 0; function < assignments.size(); ++function) {
      for (std::size_t scenario = 0; scenario < node_load.size(); ++scenario) {
        node_load[scenario][assignments[function]] +=
            function_cpu[function][scenario][assignments[function]];
      }
    }
    for (std::size_t scenario = 0; scenario < node_load.size(); ++scenario) {
      for (std::size_t node = 0; node < input.problem.nodes.size(); ++node) {
        node_ratios[scenario].insert(normalized_ratio(
            node_load[scenario][node],
            input.problem.nodes[node].cpu_capacity_microcores));
      }
    }
    for (std::size_t edge = 0; edge < routes.size(); ++edge) {
      add_route(edge, routes[edge]);
    }
  }

  void update_node(const std::size_t function, const std::size_t scenario,
                   const std::size_t old_node, const std::size_t new_node) {
    for (const auto node : {old_node, new_node}) {
      const auto ratio = normalized_ratio(
          node_load[scenario][node],
          input.problem.nodes[node].cpu_capacity_microcores);
      node_ratios[scenario].erase(node_ratios[scenario].find(ratio));
    }
    node_load[scenario][old_node] -= function_cpu[function][scenario][old_node];
    node_load[scenario][new_node] += function_cpu[function][scenario][new_node];
    for (const auto node : {old_node, new_node}) {
      node_ratios[scenario].insert(normalized_ratio(
          node_load[scenario][node],
          input.problem.nodes[node].cpu_capacity_microcores));
    }
  }

  void remove_route(const std::size_t edge, const std::size_t route) {
    for (std::size_t scenario = 0; scenario < link_load.size(); ++scenario) {
      const auto traffic = edge_traffic[edge][scenario];
      routed_traffic[scenario] -= traffic * route_links[edge][route].size();
      for (const auto link : route_links[edge][route]) {
        link_load[scenario][link] -= traffic;
      }
    }
  }

  void add_route(const std::size_t edge, const std::size_t route) {
    for (std::size_t scenario = 0; scenario < link_load.size(); ++scenario) {
      const auto traffic = edge_traffic[edge][scenario];
      routed_traffic[scenario] += traffic * route_links[edge][route].size();
      for (const auto link : route_links[edge][route]) {
        link_load[scenario][link] += traffic;
      }
    }
  }

  bool valid_target(const std::vector<std::size_t>& target_assignments,
                    const std::vector<std::size_t>& target_routes) const {
    if (target_assignments.size() != assignments.size() ||
        target_routes.size() != routes.size()) {
      return false;
    }
    for (const auto node : target_assignments) {
      if (node >= input.problem.nodes.size()) return false;
    }
    for (std::size_t edge = 0; edge < target_routes.size(); ++edge) {
      if (target_routes[edge] >= route_links[edge].size()) return false;
    }
    return true;
  }

  void apply(const std::vector<std::size_t>& target_assignments,
             const std::vector<std::size_t>& target_routes) {
    for (std::size_t function = 0; function < assignments.size(); ++function) {
      if (assignments[function] == target_assignments[function]) continue;
      for (std::size_t scenario = 0; scenario < node_load.size(); ++scenario) {
        update_node(function, scenario, assignments[function],
                    target_assignments[function]);
      }
    }
    for (std::size_t edge = 0; edge < routes.size(); ++edge) {
      if (routes[edge] == target_routes[edge]) continue;
      remove_route(edge, routes[edge]);
      add_route(edge, target_routes[edge]);
    }
    assignments = target_assignments;
    routes = target_routes;
  }

  bool transition(const std::vector<std::size_t>& target_assignments,
                  const std::vector<std::size_t>& target_routes) {
    if (!valid_target(target_assignments, target_routes)) return false;
    const auto previous_assignments = assignments;
    const auto previous_routes = routes;
    const auto previous_value = value;
    apply(target_assignments, target_routes);
    if (refresh_value()) return true;
    apply(previous_assignments, previous_routes);
    value = previous_value;
    return false;
  }

  bool refresh_value() {
    std::vector<std::uint64_t> peaks;
    for (const auto& ratios : node_ratios) peaks.push_back(*ratios.rbegin());
    const auto composed =
        compose_solver_objective(input, std::move(peaks), routed_traffic);
    if (fail_next_refresh) {
      fail_next_refresh = false;
      return false;
    }
    if (!composed.has_value()) return false;
    value = *composed;
    return true;
  }
};

std::optional<IncrementalObjectiveState> IncrementalObjectiveState::create(
    const MappingSolverInput& input, const SearchCandidate& accepted_candidate) {
  const auto& candidate = accepted_candidate.candidate;
  if (candidate.status != SolverCandidateStatus::Feasible ||
      !candidate.validation.has_value() || !candidate.validation->feasible() ||
      !candidate.objective.has_value()) {
    return std::nullopt;
  }
  auto implementation = std::make_unique<Impl>(
      input, accepted_candidate.assignments, accepted_candidate.routes);
  if (candidate.objective->numerator != implementation->value.numerator ||
      candidate.objective->denominator != implementation->value.denominator ||
      candidate.objective->scenario_peak_cpu_ppm !=
          implementation->value.scenario_peak_cpu_ppm ||
      candidate.objective->scenario_routed_traffic_bytes_per_second !=
          implementation->value.scenario_routed_traffic_bytes_per_second) {
    return std::nullopt;
  }
  return IncrementalObjectiveState(std::move(implementation));
}

IncrementalObjectiveState::IncrementalObjectiveState(
    std::unique_ptr<Impl> implementation)
    : implementation_(std::move(implementation)) {}

IncrementalObjectiveState::IncrementalObjectiveState(
    IncrementalObjectiveState&&) noexcept = default;
IncrementalObjectiveState& IncrementalObjectiveState::operator=(
    IncrementalObjectiveState&&) noexcept = default;
IncrementalObjectiveState::~IncrementalObjectiveState() = default;

bool IncrementalObjectiveState::belongs_to(const MappingSolverInput& input) const noexcept {
  return &implementation_->input == &input;
}

std::optional<MappingSolverObjectiveValue> IncrementalObjectiveState::evaluate(
    const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes) {
  const auto original_assignments = implementation_->assignments;
  const auto original_routes = implementation_->routes;
  const auto original_value = implementation_->value;
  if (!implementation_->transition(assignments, routes)) return std::nullopt;
  const auto result = implementation_->value;
  implementation_->apply(original_assignments, original_routes);
  implementation_->value = original_value;
  return result;
}

bool IncrementalObjectiveState::commit(
    const std::vector<std::size_t>& assignments,
    const std::vector<std::size_t>& routes) {
  return implementation_->transition(assignments, routes);
}

const MappingSolverObjectiveValue& IncrementalObjectiveState::objective() const
    noexcept { return implementation_->value; }

const std::vector<std::size_t>& IncrementalObjectiveState::assignments() const
    noexcept { return implementation_->assignments; }

const std::vector<std::size_t>& IncrementalObjectiveState::routes() const
    noexcept { return implementation_->routes; }

std::uint64_t IncrementalObjectiveState::link_load(
    std::size_t scenario_index, std::size_t link_index) const noexcept {
  return implementation_->link_load[scenario_index][link_index];
}

void IncrementalObjectiveState::fail_next_refresh_for_test() noexcept {
  implementation_->fail_next_refresh = true;
}

}
