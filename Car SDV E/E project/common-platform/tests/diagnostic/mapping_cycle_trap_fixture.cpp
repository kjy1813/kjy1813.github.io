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

}

Fixture make_fixture() {
  Fixture fixture{make_input(), all_assignments(), {0, 1, 2, 0, 1, 2},
                  {0, 1, 2, 1, 2, 0}};
  return fixture;
}

SolverCandidateResult evaluate_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignment) {
  std::vector<std::size_t> routes;
  for (std::size_t edge_index = 0; edge_index < input.problem.edges.size();
       ++edge_index) {
    const auto source_index = edge_index + 3;
    const auto destination_index = (edge_index + 1) % 3;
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
