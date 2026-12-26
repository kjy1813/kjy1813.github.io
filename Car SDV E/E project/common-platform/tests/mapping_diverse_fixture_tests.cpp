#include "mapping_solver_fixture.hpp"

#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::solver_fixture;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

DiversifiedFixtureConfig config() {
  return {4, 3, 2, 2, 2, 1, 1, 0, 1'000'000, 256, 1'000'000,
          SizeControlledPartition::Train, 101,
          SolverObjectiveKind::NominalWeightedMean,
          {1, 10, 1, 1'000'000, 1'000'000}};
}

std::string serialized(MappingSolverInput input) {
  std::ostringstream output;
  const auto result = write_mapping_solver_json(input, output);
  return result.status == MappingSolverInputStatus::Ready ? output.str() : "";
}

std::string topology_signature(const MappingSolverInput& input) {
  std::ostringstream output;
  for (const auto& scenario : input.problem.scenarios) output << scenario.id;
  for (const auto& node : input.problem.nodes) {
    output << node.id << node.cpu_capacity_microcores
           << node.memory_capacity_bytes << node.failure_domain_id;
  }
  for (const auto& function : input.problem.functions) {
    output << function.id << function.relative_deadline_ns
           << function.memory_bytes;
    for (const auto& node : function.allowed_nodes) output << node;
    for (const auto& period : function.periods) {
      output << period.scenario_id << period.period_ns;
    }
  }
  for (const auto& edge : input.problem.edges) {
    output << edge.id << edge.source_function_id
           << edge.destination_function_id << edge.payload_bytes;
  }
  for (const auto& relation : input.problem.relations) {
    output << static_cast<int>(relation.kind);
    for (const auto& function : relation.function_ids) output << function;
  }
  for (const auto& routes : input.route_candidates) {
    output << routes.edge_id;
    for (const auto& route : routes.candidates) {
      output << route.source_node_index << route.destination_node_index;
      for (const auto& link : route.link_ids) output << link;
    }
  }
  return output.str();
}

std::string workload_signature(const MappingSolverInput& input) {
  std::ostringstream output;
  for (const auto& function : input.problem.functions) {
    for (const auto& cost : function.cpu_costs) {
      output << cost.execution_ns_per_job << ',';
    }
  }
  for (const auto& edge : input.problem.edges) {
    for (const auto& rate : edge.rates) {
      output << rate.messages_numerator << ',';
    }
  }
  return output.str();
}

bool cpu_scenarios_compete(const MappingSolverInput& input) {
  for (std::size_t left = 0; left < input.problem.scenarios.size(); ++left) {
    for (std::size_t right = left + 1;
         right < input.problem.scenarios.size(); ++right) {
      bool left_is_larger = false;
      bool right_is_larger = false;
      for (const auto& function : input.problem.functions) {
        for (const auto& node_id : function.allowed_nodes) {
          std::uint64_t left_cost = 0;
          std::uint64_t right_cost = 0;
          for (const auto& cost : function.cpu_costs) {
            if (cost.node_id != node_id) continue;
            if (cost.scenario_id == input.problem.scenarios[left].id) {
              left_cost = cost.execution_ns_per_job;
            }
            if (cost.scenario_id == input.problem.scenarios[right].id) {
              right_cost = cost.execution_ns_per_job;
            }
          }
          left_is_larger = left_is_larger || left_cost > right_cost;
          right_is_larger = right_is_larger || right_cost > left_cost;
        }
      }
      if (!left_is_larger || !right_is_larger) return false;
    }
  }
  return true;
}

bool rate_scenarios_compete(const MappingSolverInput& input) {
  for (std::size_t left = 0; left < input.problem.scenarios.size(); ++left) {
    for (std::size_t right = left + 1;
         right < input.problem.scenarios.size(); ++right) {
      bool left_is_larger = false;
      bool right_is_larger = false;
      for (const auto& edge : input.problem.edges) {
        const auto left_rate = edge.rates[left].messages_numerator;
        const auto right_rate = edge.rates[right].messages_numerator;
        left_is_larger = left_is_larger || left_rate > right_rate;
        right_is_larger = right_is_larger || right_rate > left_rate;
      }
      if (!left_is_larger || !right_is_larger) return false;
    }
  }
  return true;
}

void test_controls_shape_a_ready_finite_route_input() {
  const auto input = make_diversified_input(config());
  std::size_t route_count = 0;
  std::size_t function_zero_fan_out = 0;
  std::size_t function_two_fan_in = 0;
  for (const auto& routes : input.route_candidates) {
    route_count += routes.candidates.size();
  }
  for (const auto& edge : input.problem.edges) {
    if (edge.source_function_id == "function-0") ++function_zero_fan_out;
    if (edge.destination_function_id == "function-2") ++function_two_fan_in;
  }
  bool option_count_matches = true;
  for (const auto& function : input.problem.functions) {
    option_count_matches =
        option_count_matches && function.allowed_nodes.size() == 2;
  }
  check(validate_mapping_solver_input(input).status ==
                MappingSolverInputStatus::Ready &&
            input.problem.functions.size() == 4 &&
            input.problem.nodes.size() == 3 &&
            input.problem.scenarios.size() == 2 &&
            input.problem.edges.size() == 5 &&
            input.problem.links.size() == 6 &&
            input.problem.relations.size() == 2 && route_count == 20 &&
            input.problem.nodes.front().cpu_capacity_microcores == 1'000'000 &&
            input.problem.nodes.front().memory_capacity_bytes == 256 &&
            input.problem.links.front().bandwidth_bytes_per_second == 1'000'000 &&
            option_count_matches && function_zero_fan_out == 2 &&
            function_two_fan_in == 2,
        "diversity controls shape one validator-ready finite-route input");
}

void test_determinism_and_partition_domain_separation() {
  const auto training = make_diversified_input(config());
  const auto repeated = make_diversified_input(config());
  auto holdout_config = config();
  holdout_config.partition = SizeControlledPartition::Holdout;
  const auto holdout = make_diversified_input(holdout_config);
  check(serialized(training) == serialized(repeated) &&
            topology_signature(training) == topology_signature(holdout) &&
            workload_signature(training) != workload_signature(holdout),
        "identical configs replay exactly while partition streams retain topology");
}

void test_scenarios_are_pairwise_competing() {
  auto diverse = config();
  diverse.scenario_count = 3;
  const auto input = make_diversified_input(diverse);
  check(cpu_scenarios_compete(input) && rate_scenarios_compete(input),
        "every scenario pair trades off CPU costs and edge rates");
}

void test_objective_does_not_change_constraints() {
  auto robust_config = config();
  robust_config.objective = SolverObjectiveKind::RobustWorst;
  auto nominal = make_diversified_input(config());
  const auto robust = make_diversified_input(robust_config);
  nominal.objective.kind = SolverObjectiveKind::RobustWorst;
  check(serialized(nominal) == serialized(robust),
        "objective selection does not change generated constraints or routes");
}

void test_small_oracle_proves_feasible_and_infeasible_cases() {
  auto small = config();
  small.maximum_fan_out = 1;
  small.colocate_pair_count = 0;
  small.separate_node_pair_count = 0;
  const auto feasible = finite_route_mapping_oracle(
      make_diversified_input(small), {16, 16});
  small.node_cpu_capacity_microcores = 1;
  const auto infeasible = finite_route_mapping_oracle(
      make_diversified_input(small), {16, 16});
  check(feasible.status ==
                FiniteRouteOracleStatus::OptimalWithinCandidates &&
            feasible.search_space_complete &&
            infeasible.status ==
                FiniteRouteOracleStatus::NoFeasibleWithinCandidates &&
            infeasible.search_space_complete,
        "complete small oracle distinguishes feasible and infeasible capacity");
}

void test_invalid_control_combinations_are_rejected() {
  auto invalid = config();
  invalid.options_per_function = invalid.node_count + 1;
  bool rejected = false;
  try {
    static_cast<void>(make_diversified_input(invalid));
  } catch (const std::invalid_argument&) {
    rejected = true;
  }
  check(rejected, "invalid diversity controls are rejected at the boundary");
}

void test_failure_domain_separation_is_an_explicit_variant() {
  auto domain_config = config();
  domain_config.colocate_pair_count = 0;
  domain_config.separate_node_pair_count = 0;
  domain_config.separate_domain_pair_count = 1;
  const auto input = make_diversified_input(domain_config);
  check(input.problem.relations.size() == 1 &&
            input.problem.relations.front().kind ==
                FunctionRelationKind::SeparateFailureDomain &&
            input.problem.nodes[0].id != input.problem.nodes[2].id &&
            input.problem.nodes[0].failure_domain_id ==
                input.problem.nodes[2].failure_domain_id &&
            input.problem.nodes[0].failure_domain_id !=
                input.problem.nodes[1].failure_domain_id,
        "failure-domain separation is explicit and differs from node separation");
}

}

int main() {
  test_controls_shape_a_ready_finite_route_input();
  test_determinism_and_partition_domain_separation();
  test_scenarios_are_pairwise_competing();
  test_objective_does_not_change_constraints();
  test_small_oracle_proves_feasible_and_infeasible_cases();
  test_invalid_control_combinations_are_rejected();
  test_failure_domain_separation_is_an_explicit_variant();
  return failures == 0 ? 0 : 1;
}
