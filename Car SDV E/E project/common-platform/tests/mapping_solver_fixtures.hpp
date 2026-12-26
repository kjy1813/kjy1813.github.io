#pragma once

#include "ee/mapping_solver.hpp"

namespace mapping_solver_test {

inline zonalsdv::ee::MappingSolverInput make_tradeoff_input(
    const zonalsdv::ee::SolverObjectiveKind objective) {
  using namespace zonalsdv::ee;
  MappingProblem problem;
  problem.scenarios = {{"s1"}, {"s2"}, {"s3"}};
  problem.nodes = {
      {"n1", 1'000'000, 10, {"can"}, {"front"}, "domain-1"},
      {"n2", 1'000'000, 10, {"ethernet"}, {"rear"}, "domain-2"},
      {"n3", 1'000'000, 10, {"ethernet"}, {"rear"}, "domain-3"},
  };
  const std::vector<FunctionPeriod> periods = {
      {"s1", 1'000'000}, {"s2", 1'000'000}, {"s3", 1'000'000}};
  problem.functions = {
      {"A", 1'000'000, 1, {"n1"}, {"can"}, "front", periods,
       {{"s1", "n1", 500'000}, {"s2", "n1", 450'000},
        {"s3", "n1", 200'000}}},
      {"B", 1'000'000, 1, {"n2"}, {"ethernet"}, "rear", periods,
       {{"s1", "n2", 200'000}, {"s2", "n2", 250'000},
        {"s3", "n2", 600'000}}},
      {"X", 1'000'000, 1, {"n1", "n2"}, {}, "", periods,
       {{"s1", "n1", 200'000}, {"s1", "n2", 200'000},
        {"s2", "n1", 200'000}, {"s2", "n2", 200'000},
        {"s3", "n1", 300'000}, {"s3", "n2", 300'000}}},
      {"T", 1'000'000, 1, {"n3"}, {"ethernet"}, "rear", periods,
       {{"s1", "n3", 0}, {"s2", "n3", 0}, {"s3", "n3", 0}}},
  };
  problem.edges = {{"data", "X", "T", 3,
                    {{"s1", 1, 2}, {"s2", 2, 3}, {"s3", 5, 2}}}};
  problem.links = {
      {"n1-n3", "n1", "n3", 10},
      {"n1-n2", "n1", "n2", 10},
      {"n2-n3", "n2", "n3", 10},
  };
  return {std::move(problem),
          {{"data", {{0, 2, {"n1-n3"}},
                     {0, 2, {"n1-n2", "n2-n3"}},
                     {1, 2, {"n2-n3"}}}}},
          {objective,
           {{"s1", 1}, {"s2", 1}, {"s3", 1}},
           10,
           1,
           1'000'000,
           100}};
}

inline std::string assigned_node(const zonalsdv::ee::FunctionMapping& mapping,
                                 const std::string& function_id) {
  for (const auto& assignment : mapping.assignments) {
    if (assignment.function_id == function_id) return assignment.node_id;
  }
  return {};
}

}
