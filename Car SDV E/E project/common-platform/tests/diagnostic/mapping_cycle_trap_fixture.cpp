#include "mapping_cycle_trap_fixture.hpp"

namespace zonalsdv::ee::mapping_cycle_trap_fixture {
namespace {

std::vector<std::vector<std::size_t>> all_assignments() {
  std::vector<std::vector<std::size_t>> assignments;
  for (std::size_t a = 0; a < 2; ++a) {
    for (std::size_t b = 1; b < 3; ++b) {
      for (std::size_t c : {std::size_t{2}, std::size_t{0}}) {
        assignments.push_back({0, 1, 2, a, b, c});
      }
    }
  }
  return assignments;
}

MappingSolverInput make_input() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"ecu-1", 1'000'000, 1'000'000, {}, {}, "domain-1"},
                  {"ecu-2", 1'000'000, 1'000'000, {}, {}, "domain-2"},
                  {"ecu-3", 1'000'000, 1'000'000, {}, {}, "domain-3"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  problem.functions = {
      {"anchor-1", 1'000'000, 1, {"ecu-1"}, {}, "", periods,
       {{"scenario", "ecu-1", 200'000}}},
      {"anchor-2", 1'000'000, 1, {"ecu-2"}, {}, "", periods,
       {{"scenario", "ecu-2", 200'000}}},
      {"anchor-3", 1'000'000, 1, {"ecu-3"}, {}, "", periods,
       {{"scenario", "ecu-3", 200'000}}},
      {"A", 1'000'000, 1, {"ecu-1", "ecu-2"}, {}, "", periods,
       {{"scenario", "ecu-1", 800'000},
        {"scenario", "ecu-2", 800'000}}},
      {"B", 1'000'000, 1, {"ecu-2", "ecu-3"}, {}, "", periods,
       {{"scenario", "ecu-2", 800'000},
        {"scenario", "ecu-3", 800'000}}},
      {"C", 1'000'000, 1, {"ecu-3", "ecu-1"}, {}, "", periods,
       {{"scenario", "ecu-3", 800'000},
        {"scenario", "ecu-1", 800'000}}}};
  problem.edges = {
      {"A-to-anchor-2", "A", "anchor-2", 10'000,
       {{"scenario", 1, 1}}},
      {"B-to-anchor-3", "B", "anchor-3", 10'000,
       {{"scenario", 1, 1}}},
      {"C-to-anchor-1", "C", "anchor-1", 10'000,
       {{"scenario", 1, 1}}}};
  problem.links = {
      {"ecu-1-to-ecu-2", "ecu-1", "ecu-2", 1'000'000},
      {"ecu-2-to-ecu-1", "ecu-2", "ecu-1", 1'000'000},
      {"ecu-2-to-ecu-3", "ecu-2", "ecu-3", 1'000'000},
      {"ecu-3-to-ecu-2", "ecu-3", "ecu-2", 1'000'000},
      {"ecu-3-to-ecu-1", "ecu-3", "ecu-1", 1'000'000},
      {"ecu-1-to-ecu-3", "ecu-1", "ecu-3", 1'000'000}};

  std::vector<EdgeRouteCandidateSet> routes = {
      {"A-to-anchor-2", {{0, 1, {"ecu-1-to-ecu-2"}}, {1, 1, {}}}},
      {"B-to-anchor-3", {{1, 2, {"ecu-2-to-ecu-3"}}, {2, 2, {}}}},
      {"C-to-anchor-1", {{2, 0, {"ecu-3-to-ecu-1"}}, {0, 0, {}}}}};
  return {std::move(problem), std::move(routes),
          {SolverObjectiveKind::NominalWeightedMean, {{"scenario", 1}}, 0,
           1, 1'000'000, 1'000'000}};
}

std::vector<std::vector<std::size_t>> four_function_assignments() {
  std::vector<std::vector<std::size_t>> assignments;
  for (const std::size_t a : {std::size_t{0}, std::size_t{4}, std::size_t{1}}) {
    for (const std::size_t b : {std::size_t{1}, std::size_t{2}}) {
      for (const std::size_t c : {std::size_t{2}, std::size_t{3}}) {
        for (const std::size_t d : {std::size_t{3}, std::size_t{0}}) {
          assignments.push_back({0, 1, 2, 3, a, b, c, d});
        }
      }
    }
  }
  return assignments;
}

MappingSolverInput make_four_function_input() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"node-0", 1'000'000, 1'000'000, {}, {}, "domain-0"},
                   {"node-1", 1'000'000, 1'000'000, {}, {}, "domain-1"},
                   {"node-2", 1'000'000, 1'000'000, {}, {}, "domain-2"},
                   {"node-3", 1'000'000, 1'000'000, {}, {}, "domain-3"},
                   {"blocked", 200'000, 1'000'000, {}, {}, "domain-4"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  const auto anchor = [&periods](const char* id, const char* node) {
    return FunctionSpec{id, 1'000'000, 1, {node}, {}, "", periods,
                        {{"scenario", node, 200'000}}};
  };
  const auto movable = [&periods](const char* id,
                                  std::vector<std::string> nodes) {
    std::vector<FunctionCpuCost> costs;
    for (const auto& node : nodes) {
      costs.push_back({"scenario", node, 800'000});
    }
    return FunctionSpec{id, 1'000'000, 1, std::move(nodes), {}, "", periods,
                        std::move(costs)};
  };
  problem.functions = {
      anchor("anchor-0", "node-0"), anchor("anchor-1", "node-1"),
      anchor("anchor-2", "node-2"), anchor("anchor-3", "node-3"),
      movable("A", {"node-0", "blocked", "node-1"}),
      movable("B", {"node-1", "node-2"}),
      movable("C", {"node-2", "node-3"}),
      movable("D", {"node-3", "node-0"})};
  problem.edges = {
      {"A-target", "A", "anchor-1", 10'000, {{"scenario", 1, 1}}},
      {"B-target", "B", "anchor-2", 10'000, {{"scenario", 1, 1}}},
      {"C-target", "C", "anchor-3", 10'000, {{"scenario", 1, 1}}},
      {"D-target", "D", "anchor-0", 10'000, {{"scenario", 1, 1}}}};
  problem.links = {{"0-1", "node-0", "node-1", 1'000'000},
                   {"1-2", "node-1", "node-2", 1'000'000},
                   {"2-3", "node-2", "node-3", 1'000'000},
                   {"3-0", "node-3", "node-0", 1'000'000},
                   {"blocked-1", "blocked", "node-1", 1'000'000}};
  std::vector<EdgeRouteCandidateSet> routes = {
      {"A-target", {{0, 1, {"0-1"}}, {4, 1, {"blocked-1"}}, {1, 1, {}}}},
      {"B-target", {{1, 2, {"1-2"}}, {2, 2, {}}}},
      {"C-target", {{2, 3, {"2-3"}}, {3, 3, {}}}},
      {"D-target", {{3, 0, {"3-0"}}, {0, 0, {}}}}};
  return {std::move(problem), std::move(routes),
          {SolverObjectiveKind::NominalWeightedMean, {{"scenario", 1}}, 0,
           1, 1'000'000, 1'000'000}};
}

}

Fixture make_fixture() {
  Fixture fixture{make_input(), all_assignments(), {0, 1, 2, 0, 1, 2},
                  {0, 1, 2, 1, 2, 0}};
  return fixture;
}

FourFunctionFixture make_four_function_fixture() {
  return {make_four_function_input(), four_function_assignments(),
          {0, 1, 2, 3, 0, 1, 2, 3},
          {0, 1, 2, 3, 1, 2, 3, 0}};
}

SolverCandidateResult evaluate_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment) {
  std::vector<std::size_t> routes;
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto& edge = input.problem.edges[edge_index];
    std::size_t source_index = 0;
    std::size_t destination_index = 0;
    for (std::size_t function_index = 0;
         function_index < input.problem.functions.size(); ++function_index) {
      if (input.problem.functions[function_index].id == edge.source_function_id) {
        source_index = function_index;
      }
      if (input.problem.functions[function_index].id ==
          edge.destination_function_id) {
        destination_index = function_index;
      }
    }
    const auto& candidates = input.route_candidates[edge_index].candidates;
    for (std::size_t candidate_index = 0;
         candidate_index < candidates.size(); ++candidate_index) {
      if (candidates[candidate_index].source_node_index ==
              assignment[source_index] &&
          candidates[candidate_index].destination_node_index ==
              assignment[destination_index]) {
        routes.push_back(candidate_index);
        break;
      }
    }
  }
  return mapping_from_solver_indices(input, assignment, routes);
}

}
