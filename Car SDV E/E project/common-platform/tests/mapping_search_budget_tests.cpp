#include "mapping_baseline_fixtures.hpp"

#include "ee/mapping.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool same_cost(const zonalsdv::ee::MappingCost& left,
               const zonalsdv::ee::MappingCost& right) {
  return left.worst_cpu_utilization_ppm == right.worst_cpu_utilization_ppm &&
         left.worst_memory_utilization_ppm ==
             right.worst_memory_utilization_ppm &&
         left.worst_link_utilization_ppm == right.worst_link_utilization_ppm &&
         left.aggregate_routed_traffic_utilization_ppm ==
             right.aggregate_routed_traffic_utilization_ppm;
}

zonalsdv::ee::MappingProblem make_high_branching_problem() {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"nominal"}};
  problem.nodes.push_back(
      {"source", 1'000'000, 100, {}, {}, "fault-source"});
  for (std::size_t layer = 1; layer <= 3; ++layer) {
    for (std::size_t branch = 0; branch < 4; ++branch) {
      const auto id = "layer-" + std::to_string(layer) + "-" +
                      std::to_string(branch);
      problem.nodes.push_back(
          {id, 1'000'000, 100, {}, {}, "fault-" + id});
    }
  }
  for (std::size_t branch = 0; branch < 4; ++branch) {
    const auto id = "dead-end-" + std::to_string(branch);
    problem.nodes.push_back(
        {id, 1'000'000, 100, {}, {}, "fault-" + id});
  }
  problem.nodes.push_back({"sink", 1'000'000, 100, {}, {}, "fault-sink"});
  problem.functions = {
      {"producer", 1'000'000, 10, {"source"}, {}, "",
       {{"nominal", 1'000'000}}, {{"nominal", "source", 100'000}}},
      {"consumer", 1'000'000, 10, {"sink"}, {}, "",
       {{"nominal", 1'000'000}}, {{"nominal", "sink", 100'000}}},
  };
  problem.edges = {
      {"data", "producer", "consumer", 1, {{"nominal", 1, 1}}},
  };

  const auto add_link = [&](const std::string& source,
                            const std::string& destination) {
    problem.links.push_back({source + "-to-" + destination, source,
                             destination, 1'000});
  };
  for (std::size_t branch = 0; branch < 4; ++branch) {
    add_link("source", "dead-end-" + std::to_string(branch));
  }
  for (std::size_t branch = 0; branch < 4; ++branch) {
    add_link("source", "layer-1-" + std::to_string(branch));
    add_link("layer-3-" + std::to_string(branch), "sink");
  }
  for (std::size_t layer = 1; layer < 3; ++layer) {
    for (std::size_t source = 0; source < 4; ++source) {
      for (std::size_t destination = 0; destination < 4; ++destination) {
        add_link("layer-" + std::to_string(layer) + "-" +
                     std::to_string(source),
                 "layer-" + std::to_string(layer + 1) + "-" +
                     std::to_string(destination));
      }
    }
  }
  return problem;
}

void test_global_path_budget_bounds_exhaustive_and_greedy_search() {
  constexpr std::uint64_t path_budget = 60;
  const auto problem = make_high_branching_problem();
  const auto exhaustive = zonalsdv::ee::exhaustive_mapping_oracle(
      problem, {1, 1'000, path_budget});
  check(exhaustive.status ==
                zonalsdv::ee::MappingCandidateStatus::SearchLimitReached &&
            exhaustive.path_exploration_steps == path_budget &&
            exhaustive.path_exploration_limit_reached &&
            exhaustive.assignment_combinations_evaluated == 1 &&
            exhaustive.route_combinations_evaluated == 0 &&
            exhaustive.assignment_space_complete &&
            !exhaustive.routing_space_complete &&
            !exhaustive.mapping.has_value(),
        "exhaustive path generation counts dead ends and stops at the budget");

  const auto greedy =
      zonalsdv::ee::capacity_aware_greedy_mapping(problem, {path_budget});
  check(greedy.status ==
                zonalsdv::ee::MappingCandidateStatus::SearchLimitReached &&
            greedy.path_exploration_steps == path_budget &&
            greedy.path_exploration_limit_reached &&
            !greedy.routing_space_complete && !greedy.mapping.has_value(),
        "greedy canonical routing stops at the global exploration budget");

  const auto communication =
      zonalsdv::ee::communication_aware_greedy_mapping(problem, {path_budget});
  check(communication.status ==
                zonalsdv::ee::MappingCandidateStatus::SearchLimitReached &&
            communication.path_exploration_steps == path_budget &&
            communication.path_exploration_limit_reached &&
            !communication.mapping.has_value(),
        "communication scoring shares one global path exploration budget");
}

void test_complete_tiny_search_matches_independent_enumeration() {
  const auto problem = mapping_test::make_greedy_problem();
  const std::vector<zonalsdv::ee::FunctionMapping> candidates = {
      {{{"producer", "node-a"}, {"consumer", "node-a"}},
       {{"data", {}}}},
      {{{"producer", "node-a"}, {"consumer", "node-b"}},
       {{"data", {"a-b"}}}},
      {{{"producer", "node-b"}, {"consumer", "node-a"}},
       {{"data", {"b-a"}}}},
      {{{"producer", "node-b"}, {"consumer", "node-b"}},
       {{"data", {}}}},
  };
  std::size_t expected_index = 0;
  auto expected = zonalsdv::ee::evaluate_mapping_cost(problem, candidates[0]);
  for (std::size_t index = 1; index < candidates.size(); ++index) {
    const auto evaluation =
        zonalsdv::ee::evaluate_mapping_cost(problem, candidates[index]);
    if (zonalsdv::ee::mapping_cost_less(*evaluation.cost, *expected.cost)) {
      expected_index = index;
      expected = evaluation;
    }
  }

  const auto actual = zonalsdv::ee::exhaustive_mapping_oracle(
      problem, {4, 4, 10'000});
  check(actual.status == zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            actual.mapping.has_value() && actual.cost.has_value() &&
            actual.assignment_space_complete && actual.routing_space_complete &&
            !actual.path_exploration_limit_reached &&
            mapping_test::same_mapping(*actual.mapping,
                                       candidates[expected_index]) &&
            same_cost(*actual.cost, *expected.cost),
        "complete tiny search matches independent candidate enumeration");
}

}

int main() {
  test_global_path_budget_bounds_exhaustive_and_greedy_search();
  test_complete_tiny_search_matches_independent_enumeration();
  return failures == 0 ? 0 : 1;
}
