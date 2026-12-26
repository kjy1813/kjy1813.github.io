#include "mapping_solver_fixture.hpp"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace zonalsdv::ee::solver_fixture {
namespace {

SolverObjectiveConfig objective_config(const SolverObjectiveKind kind,
                                       const std::vector<ScenarioSpec>& scenarios) {
  SolverObjectiveConfig config{kind, {}, 10, 1, 1'000'000, 100};
  for (const auto& scenario : scenarios) {
    config.scenario_weights.push_back({scenario.id, 1});
  }
  return config;
}

MappingSolverInput tradeoff(const SolverObjectiveKind kind) {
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
  problem.links = {{"n1-n3", "n1", "n3", 10},
                   {"n1-n2", "n1", "n2", 10},
                   {"n2-n3", "n2", "n3", 10}};
  auto objective = objective_config(kind, problem.scenarios);
  return {std::move(problem),
          {{"data", {{0, 2, {"n1-n3"}},
                     {0, 2, {"n1-n2", "n2-n3"}},
                     {1, 2, {"n2-n3"}}}}},
          std::move(objective)};
}

MappingSolverInput constrained(const SolverObjectiveKind kind,
                               const bool infeasible) {
  MappingProblem problem;
  problem.scenarios = {{"steady"}, {"burst"}};
  problem.nodes = {
      {"front", 700'000, 50, {"can"}, {"front"}, "domain-front"},
      {"central", 800'000, 50, {"ethernet"}, {"center"}, "domain-central"},
      {"rear", 700'000, 50, {"can"}, {"rear"}, "domain-rear"},
  };
  const std::vector<FunctionPeriod> periods = {
      {"steady", 1'000'000}, {"burst", 500'000}};
  problem.functions = {
      {"sensor", 400'000, 10, {"front"}, {"can"}, "front", periods,
       {{"steady", "front", 100'000}, {"burst", "front", 150'000}}},
      {"fusion", 400'000, 20, {"front", "central"}, {}, "", periods,
       {{"steady", "front", 150'000}, {"steady", "central", 100'000},
        {"burst", "front", 200'000}, {"burst", "central", 150'000}}},
      {"logger", 400'000, 20, {"central", "rear"}, {}, "", periods,
       {{"steady", "central", 100'000}, {"steady", "rear", 150'000},
        {"burst", "central", 150'000}, {"burst", "rear", 200'000}}},
      {"watchdog", 400'000, 10, {"central", "rear"}, {}, "", periods,
       {{"steady", "central", 50'000}, {"steady", "rear", 50'000},
        {"burst", "central", 50'000}, {"burst", "rear", 50'000}}},
  };
  problem.edges = {
      {"fusion-log", "fusion", "logger", 5,
       {{"steady", 1, 2}, {"burst", 3, 2}}},
      {"log-watch", "logger", "watchdog", 2,
       {{"steady", 1, 1}, {"burst", 5, 2}}},
  };
  problem.links = {{"front-central", "front", "central", 20},
                   {"front-rear", "front", "rear", 20},
                   {"central-rear", "central", "rear", 20},
                   {"rear-central", "rear", "central", 20}};
  problem.relations = {
      {FunctionRelationKind::ColocateNode, {"sensor", "fusion"}},
      {FunctionRelationKind::SeparateNode, {"logger", "watchdog"}},
      {FunctionRelationKind::SeparateFailureDomain, {"fusion", "logger"}},
  };
  if (infeasible) {
    problem.relations.push_back(
        {FunctionRelationKind::SeparateNode, {"sensor", "fusion"}});
  }
  auto objective = objective_config(kind, problem.scenarios);
  return {std::move(problem),
          {{"fusion-log", {{0, 1, {"front-central"}},
                           {0, 2, {"front-rear"}},
                           {1, 1, {}},
                           {1, 2, {"central-rear"}}}},
           {"log-watch", {{1, 1, {}},
                          {1, 2, {"central-rear"}},
                          {2, 1, {"rear-central"}},
                          {2, 2, {}}}}},
          std::move(objective)};
}

}

MappingSolverInput make_input(const std::string_view fixture_name,
                              const SolverObjectiveKind objective) {
  if (fixture_name == "tradeoff") return tradeoff(objective);
  if (fixture_name == "constraints") return constrained(objective, false);
  if (fixture_name == "infeasible") return constrained(objective, true);
  throw std::invalid_argument("unknown mapping solver fixture");
}

}
