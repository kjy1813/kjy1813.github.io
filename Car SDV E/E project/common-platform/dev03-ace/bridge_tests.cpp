#include "route_bridge.hpp"
#include "mapping_solver_fixture.hpp"
#include "mapping_solver_internal.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::dev03;
using namespace zonalsdv::ee::solver_fixture;

void check(bool condition, const char* text) {
  if (!condition) { std::cerr << "FAIL " << text << '\n'; std::exit(1); }
}
bool same(const MappingValidationReport& a, const MappingValidationReport& b) {
  if (a.status != b.status || a.issues.size() != b.issues.size()) return false;
  for (std::size_t index = 0; index < a.issues.size(); ++index) {
    const auto& x = a.issues[index]; const auto& y = b.issues[index];
    if (x.code != y.code || x.subject_id != y.subject_id || x.scenario_id != y.scenario_id ||
        x.observed_value != y.observed_value || x.limit_value != y.limit_value) return false;
  }
  return true;
}
std::size_t function_index(const MappingProblem& p, const std::string& id) {
  return static_cast<std::size_t>(std::find_if(p.functions.begin(), p.functions.end(),
      [&](const auto& value) { return value.id == id; }) - p.functions.begin());
}
std::vector<std::size_t> routes_for(const MappingSolverInput& input,
                                    const std::vector<std::size_t>& assignments) {
  std::vector<std::size_t> result;
  for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
    const auto& spec = input.problem.edges[edge];
    const auto source = assignments[function_index(input.problem, spec.source_function_id)];
    const auto destination = assignments[function_index(input.problem, spec.destination_function_id)];
    const auto& candidates = input.route_candidates[edge].candidates;
    const auto it = std::find_if(candidates.begin(), candidates.end(), [&](const auto& route) {
      return route.source_node_index == source && route.destination_node_index == destination;
    });
    check(it != candidates.end(), "route exists");
    result.push_back(static_cast<std::size_t>(it - candidates.begin()));
  }
  return result;
}
FunctionMapping materialize(const MappingSolverInput& input, const std::vector<std::size_t>& assignments,
                            const std::vector<std::size_t>& routes) {
  FunctionMapping result;
  for (std::size_t function = 0; function < assignments.size(); ++function)
    result.assignments.push_back({input.problem.functions[function].id, input.problem.nodes[assignments[function]].id});
  for (std::size_t edge = 0; edge < routes.size(); ++edge)
    result.routes.push_back({input.problem.edges[edge].id, input.route_candidates[edge].candidates[routes[edge]].link_ids});
  return result;
}
int main() {
  for (const std::size_t size : {8U, 16U, 32U}) {
    const DiversifiedFixtureConfig config{size, 4, 2, 2, 2, 1, 1, 1, 1000000, 1024, 1000000,
      SizeControlledPartition::Train, 101, SolverObjectiveKind::NominalWeightedMean,
      {1, 10, 1, 1000000, 1000000}};
    const auto input = make_diversified_input(config);
    std::vector<std::size_t> assignments;
    for (const auto& function : input.problem.functions) {
      const auto node = std::find_if(input.problem.nodes.begin(), input.problem.nodes.end(),
          [&](const auto& value) { return value.id == function.allowed_nodes[0]; });
      assignments.push_back(static_cast<std::size_t>(node - input.problem.nodes.begin()));
    }
    for (bool fusion : {false, true}) {
      RouteBridge bridge(input, {true, false, fusion});
      check(bridge.input_validation().status == MappingSolverInputStatus::Ready, "validated bridge input");
      auto routes = routes_for(input, assignments);
      auto initial = bridge.evaluate_indices(assignments, routes);
      check(initial.has_value() && same(initial->report, validate_mapping(input.problem, materialize(input, assignments, routes))), "initial");
      const auto objective = bridge.pending_objective();
      const auto reference_objective = detail::evaluate_solver_objective(input, materialize(input, assignments, routes));
      check(objective.has_value(), "feasible initial objective");
      check(objective.has_value() == reference_objective.has_value(), "objective availability");
      if (objective) check(objective->numerator == reference_objective->numerator &&
                           objective->denominator == reference_objective->denominator &&
                           objective->scenario_peak_cpu_ppm == reference_objective->scenario_peak_cpu_ppm &&
                           objective->scenario_routed_traffic_bytes_per_second == reference_objective->scenario_routed_traffic_bytes_per_second,
                           "full objective fallback");
      check(bridge.commit(), "initial commit");
      check(!bridge.pending_objective().has_value(), "objective cleared on commit");
      check(bridge.evaluate_indices(assignments, routes).has_value(), "verified candidate");
      check(bridge.commit_verified(), "verified feasible commit");
      check(!bridge.commit_verified(), "verified commit requires pending candidate");
      if (size == 8 && !fusion) {
        std::vector<std::pair<std::vector<std::size_t>, std::vector<std::size_t>>> rejected;
        auto short_assignments = assignments;
        short_assignments.pop_back();
        rejected.emplace_back(short_assignments, routes);
        auto short_routes = routes;
        short_routes.pop_back();
        rejected.emplace_back(assignments, short_routes);
        auto invalid_node = assignments;
        invalid_node[0] = input.problem.nodes.size();
        rejected.emplace_back(invalid_node, routes);
        auto invalid_route = routes;
        invalid_route[0] = input.route_candidates[0].candidates.size();
        rejected.emplace_back(assignments, invalid_route);
        const auto& edge = input.problem.edges[0];
        const auto source = assignments[function_index(input.problem, edge.source_function_id)];
        const auto destination = assignments[function_index(input.problem, edge.destination_function_id)];
        bool source_case = false;
        bool destination_case = false;
        for (std::size_t index = 0; index < input.route_candidates[0].candidates.size(); ++index) {
          const auto& route = input.route_candidates[0].candidates[index];
          if ((!source_case && route.source_node_index != source && route.destination_node_index == destination) ||
              (!destination_case && route.source_node_index == source && route.destination_node_index != destination)) {
            auto mismatch = routes;
            mismatch[0] = index;
            rejected.emplace_back(assignments, mismatch);
            if (route.source_node_index != source) source_case = true;
            else destination_case = true;
          }
        }
        check(source_case && destination_case, "endpoint rejection fixtures");
        for (const auto& invalid : rejected) {
          check(bridge.evaluate_indices(assignments, routes).has_value(), "valid pending before rejection");
          check(bridge.pending_objective().has_value(), "pending objective before rejection");
          check(!bridge.evaluate_indices(invalid.first, invalid.second).has_value(), "candidate rejected");
          check(!bridge.pending_objective().has_value(), "rejected candidate clears pending objective");
          check(!bridge.commit(), "rejected candidate clears pending commit");
        }
        auto overloaded_input = input;
        for (auto& node : overloaded_input.problem.nodes) node.cpu_capacity_microcores = 1;
        RouteBridge overloaded(overloaded_input);
        const auto infeasible = overloaded.evaluate_indices(assignments, routes);
        check(infeasible.has_value() && !infeasible->report.feasible(), "overloaded candidate");
        check(!overloaded.commit_verified(), "verified commit rejects infeasible candidate");
        check(!overloaded.commit(), "failed verification clears pending candidate");
        auto invalid_input = input;
        invalid_input.objective.cpu_scale_ppm = 0;
        RouteBridge unready(invalid_input);
        check(unready.input_validation().status != MappingSolverInputStatus::Ready, "invalid input status");
        check(!unready.evaluate_indices(assignments, routes).has_value(), "invalid input rejected");
        check(!unready.pending_objective().has_value() && !unready.commit(), "invalid input has no pending transaction");
      }
      for (std::size_t function = 0; function < size; ++function) {
        auto candidate = assignments;
        const auto& target = input.problem.functions[function].allowed_nodes[1];
        const auto node = std::find_if(input.problem.nodes.begin(), input.problem.nodes.end(),
            [&](const auto& value) { return value.id == target; });
        candidate[function] = static_cast<std::size_t>(node - input.problem.nodes.begin());
        auto candidate_routes = routes_for(input, candidate);
        auto result = bridge.evaluate_indices(candidate, candidate_routes);
        check(result.has_value() && result->plan == Plan::Incremental, "diverse incremental plan");
        check(same(result->report, validate_mapping(input.problem, materialize(input, candidate, candidate_routes))), "diverse exact report");
        bridge.rollback();
      }
      check(!bridge.evaluate_indices({}, {}).has_value(), "invalid indices rejected");
    }
    std::cout << "PASS diverse F=" << size << " moves=" << size << " fusion=2\n";
  }
}
