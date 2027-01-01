#include "mapping_solver_fixture.hpp"

#include <cstdint>
#include <iostream>
#include <set>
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

SizeControlledFixtureConfig config(
    const std::size_t function_count,
    const SizeControlledPartition partition = SizeControlledPartition::Train,
    const std::uint64_t seed = 101,
    const SolverObjectiveKind objective =
        SolverObjectiveKind::NominalWeightedMean) {
  return {function_count,
          partition,
          seed,
          objective,
          {1, 10, 1, 1'000'000, 1'000'000}};
}

std::string serialized(MappingSolverInput input) {
  std::ostringstream output;
  const auto result = write_mapping_solver_json(input, output);
  return result.status == MappingSolverInputStatus::Ready ? output.str() : "";
}

std::string topology_signature(const MappingSolverInput& input) {
  std::ostringstream output;
  for (const auto& scenario : input.problem.scenarios) output << scenario.id << ';';
  for (const auto& node : input.problem.nodes) {
    output << node.id << ':' << node.cpu_capacity_microcores << ':'
           << node.memory_capacity_bytes << ':' << node.failure_domain_id << ';';
  }
  for (const auto& function : input.problem.functions) {
    output << function.id << ':' << function.relative_deadline_ns << ':'
           << function.memory_bytes << ':';
    for (const auto& node_id : function.allowed_nodes) output << node_id << ',';
    output << ':';
    for (const auto& period : function.periods) {
      output << period.scenario_id << '=' << period.period_ns << ',';
    }
    output << ';';
  }
  for (const auto& edge : input.problem.edges) {
    output << edge.id << ':' << edge.source_function_id << ':'
           << edge.destination_function_id << ':' << edge.payload_bytes << ';';
  }
  for (const auto& link : input.problem.links) {
    output << link.id << ':' << link.source_node_id << ':'
           << link.destination_node_id << ':'
           << link.bandwidth_bytes_per_second << ';';
  }
  for (const auto& route_set : input.route_candidates) {
    output << route_set.edge_id << ':';
    for (const auto& route : route_set.candidates) {
      output << route.source_node_index << '>' << route.destination_node_index
             << '[';
      for (const auto& link_id : route.link_ids) output << link_id << ',';
      output << ']';
    }
    output << ';';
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
      output << rate.messages_numerator << '/' << rate.messages_denominator
             << ',';
    }
  }
  return output.str();
}

void test_supported_sizes_generate_ready_inputs() {
  for (const auto function_count : std::vector<std::size_t>{4, 8, 16, 32, 64}) {
    const auto input = make_size_controlled_input(config(function_count));
    const auto validation = validate_mapping_solver_input(input);
    bool four_routes_per_edge = true;
    for (const auto& routes : input.route_candidates) {
      four_routes_per_edge =
          four_routes_per_edge && routes.candidates.size() == 4;
    }
    check(validation.status == MappingSolverInputStatus::Ready &&
              input.problem.functions.size() == function_count &&
              input.problem.nodes.size() == 4 &&
              input.problem.edges.size() == function_count - 1 &&
              input.problem.links.size() == 12 && four_routes_per_edge,
          ("supported size " + std::to_string(function_count) +
           " generates a validator-ready bounded model")
              .c_str());
  }
}

void test_determinism_partition_separation_and_objective_equivalence() {
  const auto training = make_size_controlled_input(config(8));
  const auto repeated = make_size_controlled_input(config(8));
  const auto validation = make_size_controlled_input(
      config(8, SizeControlledPartition::Validation, 202));
  const auto holdout = make_size_controlled_input(
      config(8, SizeControlledPartition::Holdout, 303));
  check(serialized(training) == serialized(repeated),
        "same complete config produces byte-identical solver input");
  check(topology_signature(training) == topology_signature(validation) &&
            topology_signature(training) == topology_signature(holdout),
        "train validation and holdout retain one candidate-route topology");
  check(workload_signature(training) != workload_signature(validation) &&
            workload_signature(training) != workload_signature(holdout) &&
            workload_signature(validation) != workload_signature(holdout),
        "caller-supplied partition seeds produce distinct workload data");

  auto nominal = make_size_controlled_input(config(8));
  const auto robust = make_size_controlled_input(
      config(8, SizeControlledPartition::Train, 101,
             SolverObjectiveKind::RobustWorst));
  nominal.objective.kind = SolverObjectiveKind::RobustWorst;
  check(serialized(nominal) == serialized(robust),
        "nominal and robust use identical workload constraints candidates and scales");
}

void test_small_complete_oracles_use_multiple_nodes() {
  for (const auto function_count : std::vector<std::size_t>{4, 8}) {
    const auto limit = std::uint64_t{1} << function_count;
    const auto result = finite_route_mapping_oracle(
        make_size_controlled_input(config(function_count)), {limit, limit});
    std::set<std::string> placed_nodes;
    if (result.mapping.has_value()) {
      for (const auto& assignment : result.mapping->assignments) {
        placed_nodes.insert(assignment.node_id);
      }
    }
    check(result.status == FiniteRouteOracleStatus::OptimalWithinCandidates &&
              result.search_space_complete &&
              result.assignment_combinations_evaluated == limit &&
              result.route_combinations_evaluated == limit &&
              placed_nodes.size() > 1,
          (std::to_string(function_count) +
           "-function oracle is complete feasible and uses multiple nodes")
              .c_str());
  }
}

void test_configuration_boundaries_are_explicit() {
  bool unsupported_size = false;
  try {
    static_cast<void>(make_size_controlled_input(config(6)));
  } catch (const std::invalid_argument&) {
    unsupported_size = true;
  }
  check(unsupported_size, "unsupported sizes are rejected");
}

}

int main() {
  test_supported_sizes_generate_ready_inputs();
  test_determinism_partition_separation_and_objective_equivalence();
  test_small_complete_oracles_use_multiple_nodes();
  test_configuration_boundaries_are_explicit();
  return failures == 0 ? 0 : 1;
}
