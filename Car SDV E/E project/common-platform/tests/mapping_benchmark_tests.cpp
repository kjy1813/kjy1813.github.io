#include "ee/mapping_benchmark.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using zonalsdv::ee::FunctionMapping;
using zonalsdv::ee::MappingCost;
using zonalsdv::ee::MappingProblem;
using zonalsdv::ee::benchmark::Fixture;
using zonalsdv::ee::benchmark::RunResult;
using zonalsdv::ee::benchmark::Strategy;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool same_cost(const MappingCost& left, const MappingCost& right) {
  return left.worst_cpu_utilization_ppm == right.worst_cpu_utilization_ppm &&
         left.worst_memory_utilization_ppm ==
             right.worst_memory_utilization_ppm &&
         left.worst_link_utilization_ppm == right.worst_link_utilization_ppm &&
         left.aggregate_routed_traffic_utilization_ppm ==
             right.aggregate_routed_traffic_utilization_ppm;
}

bool same_mapping(const FunctionMapping& left, const FunctionMapping& right) {
  if (left.assignments.size() != right.assignments.size() ||
      left.routes.size() != right.routes.size()) {
    return false;
  }
  for (std::size_t index = 0; index < left.assignments.size(); ++index) {
    if (left.assignments[index].function_id !=
            right.assignments[index].function_id ||
        left.assignments[index].node_id != right.assignments[index].node_id) {
      return false;
    }
  }
  for (std::size_t index = 0; index < left.routes.size(); ++index) {
    if (left.routes[index].edge_id != right.routes[index].edge_id ||
        left.routes[index].link_ids != right.routes[index].link_ids) {
      return false;
    }
  }
  return true;
}

std::size_t node_index(const MappingProblem& problem, const std::string& id) {
  return static_cast<std::size_t>(
      std::find_if(problem.nodes.begin(), problem.nodes.end(),
                   [&](const auto& node) { return node.id == id; }) -
      problem.nodes.begin());
}

std::vector<std::string> independent_tree_route(const MappingProblem& problem,
                                                const std::string& source,
                                                const std::string& destination) {
  if (source == destination) return {};
  const auto source_index = node_index(problem, source);
  const auto destination_index = node_index(problem, destination);
  std::vector<bool> discovered(problem.nodes.size(), false);
  std::vector<std::size_t> predecessor_node(problem.nodes.size());
  std::vector<std::size_t> predecessor_link(problem.nodes.size());
  std::deque<std::size_t> frontier{source_index};
  discovered[source_index] = true;
  while (!frontier.empty() && !discovered[destination_index]) {
    const auto current = frontier.front();
    frontier.pop_front();
    for (std::size_t link_index = 0; link_index < problem.links.size();
         ++link_index) {
      const auto& link = problem.links[link_index];
      if (link.source_node_id != problem.nodes[current].id) continue;
      const auto next = node_index(problem, link.destination_node_id);
      if (discovered[next]) continue;
      discovered[next] = true;
      predecessor_node[next] = current;
      predecessor_link[next] = link_index;
      frontier.push_back(next);
    }
  }
  std::vector<std::string> route;
  for (auto current = destination_index; current != source_index;
       current = predecessor_node[current]) {
    route.push_back(problem.links[predecessor_link[current]].id);
  }
  std::reverse(route.begin(), route.end());
  return route;
}

FunctionMapping independent_mapping(const Fixture& fixture,
                                    const std::uint64_t assignment_mask) {
  FunctionMapping mapping;
  for (std::size_t index = 0; index < fixture.problem.functions.size(); ++index) {
    const auto& function = fixture.problem.functions[index];
    const auto choice = static_cast<std::size_t>((assignment_mask >> index) & 1U);
    mapping.assignments.push_back({function.id, function.allowed_nodes[choice]});
  }
  const auto assigned_node = [&](const std::string& function_id) {
    const auto assignment = std::find_if(
        mapping.assignments.begin(), mapping.assignments.end(),
        [&](const auto& value) { return value.function_id == function_id; });
    return assignment->node_id;
  };
  for (const auto& edge : fixture.problem.edges) {
    mapping.routes.push_back(
        {edge.id,
         independent_tree_route(fixture.problem,
                                assigned_node(edge.source_function_id),
                                assigned_node(edge.destination_function_id))});
  }
  return mapping;
}

struct IndependentResult {
  FunctionMapping mapping;
  MappingCost cost;
  std::size_t feasible_count{};
};

IndependentResult independent_oracle(const Fixture& fixture) {
  IndependentResult result;
  bool has_candidate = false;
  for (std::uint64_t mask = 0; mask < 16; ++mask) {
    auto mapping = independent_mapping(fixture, mask);
    const auto evaluation =
        zonalsdv::ee::evaluate_mapping_cost(fixture.problem, mapping);
    if (!evaluation.validation.feasible()) continue;
    ++result.feasible_count;
    if (!has_candidate ||
        zonalsdv::ee::mapping_cost_less(*evaluation.cost, result.cost)) {
      result.mapping = std::move(mapping);
      result.cost = *evaluation.cost;
      has_candidate = true;
    }
  }
  return result;
}

std::vector<std::size_t> outgoing_degrees(const Fixture& fixture) {
  std::vector<std::size_t> degrees(fixture.problem.nodes.size(), 0);
  for (const auto& link : fixture.problem.links) {
    ++degrees[node_index(fixture.problem, link.source_node_id)];
  }
  std::sort(degrees.begin(), degrees.end());
  return degrees;
}

void test_shared_graph_real_choices_and_matched_resources() {
  const auto fixtures = zonalsdv::ee::benchmark::make_fixtures();
  check(fixtures.size() == 3, "benchmark exposes three topology variants");
  const auto& reference = fixtures.front();
  bool shared_graph = true;
  bool two_choices = true;
  bool matched_resources = true;
  for (const auto& fixture : fixtures) {
    matched_resources =
        matched_resources &&
        fixture.total_cpu_capacity_microcores == 4'000'000 &&
        fixture.total_memory_capacity_bytes == 1'000 &&
        fixture.total_directed_link_capacity_bytes_per_second == 1'600'000 &&
        fixture.problem.nodes.size() == 5 && fixture.problem.links.size() == 8;
    for (const auto& function : fixture.problem.functions) {
      two_choices = two_choices && function.allowed_nodes.size() == 2 &&
                    function.cpu_costs.size() == 6;
    }
    for (std::size_t index = 0; index < reference.problem.functions.size();
         ++index) {
      const auto& left = reference.problem.functions[index];
      const auto& right = fixture.problem.functions[index];
      shared_graph = shared_graph && left.id == right.id &&
                     left.relative_deadline_ns == right.relative_deadline_ns &&
                     left.memory_bytes == right.memory_bytes &&
                     left.periods.size() == right.periods.size();
    }
    for (std::size_t index = 0; index < reference.problem.edges.size(); ++index) {
      const auto& left = reference.problem.edges[index];
      const auto& right = fixture.problem.edges[index];
      shared_graph = shared_graph && left.id == right.id &&
                     left.source_function_id == right.source_function_id &&
                     left.destination_function_id == right.destination_function_id &&
                     left.payload_bytes == right.payload_bytes;
    }
  }
  check(shared_graph && two_choices,
        "topologies share graph semantics and every function has two choices");
  check(matched_resources,
        "topologies match total CPU, RAM, link count and link capacity");
  check(outgoing_degrees(fixtures[0]) ==
            std::vector<std::size_t>({1, 1, 2, 2, 2}) &&
            outgoing_degrees(fixtures[1]) ==
                std::vector<std::size_t>({1, 1, 1, 1, 4}) &&
            outgoing_degrees(fixtures[2]) ==
                std::vector<std::size_t>({1, 1, 1, 2, 3}),
        "distributed, domain and zonal fixtures have distinct tree structures");
}

void test_candidates_validate_and_make_real_choices() {
  bool all_valid = true;
  bool communication_choice_differs = false;
  for (const auto& fixture : zonalsdv::ee::benchmark::make_fixtures()) {
    const auto manual = zonalsdv::ee::benchmark::run(fixture, Strategy::Manual);
    const auto capacity =
        zonalsdv::ee::benchmark::run(fixture, Strategy::CapacityAware);
    const auto communication =
        zonalsdv::ee::benchmark::run(fixture, Strategy::CommunicationAware);
    const auto oracle =
        zonalsdv::ee::benchmark::run(fixture, Strategy::ExhaustiveOracle);
    const std::vector<const RunResult*> results = {&manual, &capacity,
                                                   &communication, &oracle};
    for (const auto* result : results) {
      all_valid = all_valid &&
                  result->candidate.status ==
                      zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
                  result->candidate.mapping.has_value() &&
                  zonalsdv::ee::validate_mapping(
                      fixture.problem, *result->candidate.mapping)
                      .feasible() &&
                  result->candidate.cost.has_value() &&
                  result->metrics.has_value();
    }
    communication_choice_differs =
        communication_choice_differs ||
        !same_mapping(*capacity.candidate.mapping,
                      *communication.candidate.mapping);
  }
  check(all_valid, "manual, greedy and oracle candidates all validate");
  check(communication_choice_differs,
        "communication-aware placement makes an actual alternate choice");
}

void test_metrics_are_deterministic_and_have_expected_raw_values() {
  const auto fixtures = zonalsdv::ee::benchmark::make_fixtures();
  const auto first =
      zonalsdv::ee::benchmark::run(fixtures[0], Strategy::Manual);
  const auto second =
      zonalsdv::ee::benchmark::run(fixtures[0], Strategy::Manual);
  check(same_mapping(*first.candidate.mapping, *second.candidate.mapping) &&
            same_cost(*first.candidate.cost, *second.candidate.cost),
        "placement and objective metrics are deterministic");
  const auto& perception = first.metrics->scenario_headroom[1];
  check(first.candidate.cost->worst_cpu_utilization_ppm == 550'000 &&
            first.candidate.cost->worst_memory_utilization_ppm == 320'000 &&
            first.candidate.cost->worst_link_utilization_ppm == 500'000 &&
            first.candidate.cost
                    ->aggregate_routed_traffic_utilization_ppm == 66'500 &&
            perception.inter_node_bytes_per_second == 132'000 &&
            perception.routed_link_bytes_per_second == 138'400 &&
            perception.minimum_resource_headroom_ppm == 450'000,
        "distributed manual metrics retain expected raw traffic and headroom");
}

void test_complete_oracle_matches_independent_enumeration() {
  bool all_match = true;
  for (const auto& fixture : zonalsdv::ee::benchmark::make_fixtures()) {
    const auto expected = independent_oracle(fixture);
    const auto actual =
        zonalsdv::ee::benchmark::run(fixture, Strategy::ExhaustiveOracle);
    all_match = all_match && expected.feasible_count >= 2 &&
                actual.candidate.assignment_combinations_evaluated == 16 &&
                actual.candidate.route_combinations_evaluated == 16 &&
                actual.candidate.assignment_space_complete &&
                actual.candidate.routing_space_complete &&
                !actual.candidate.path_exploration_limit_reached &&
                same_mapping(expected.mapping, *actual.candidate.mapping) &&
                same_cost(expected.cost, *actual.candidate.cost);
  }
  check(all_match,
        "complete tiny oracle matches independent 16-assignment enumeration");
}

}

int main() {
  test_shared_graph_real_choices_and_matched_resources();
  test_candidates_validate_and_make_real_choices();
  test_metrics_are_deterministic_and_have_expected_raw_values();
  test_complete_oracle_matches_independent_enumeration();
  return failures == 0 ? 0 : 1;
}
