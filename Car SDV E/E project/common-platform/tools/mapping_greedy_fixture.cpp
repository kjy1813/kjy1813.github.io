#include "mapping_greedy_comparison.hpp"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace zonalsdv::ee::greedy_comparison {
namespace {

constexpr std::uint64_t node_cpu_capacity = 1'000'000;
constexpr std::uint64_t node_memory_capacity = 1'000;
constexpr std::uint64_t link_capacity = 1'000'000;

FunctionSpec function(const std::string& id,
                      std::vector<std::string> allowed_nodes) {
  FunctionSpec value{id,
                     1'000'000,
                     100,
                     std::move(allowed_nodes),
                     {},
                     "",
                     {{"nominal", 1'000'000}},
                     {}};
  for (const auto& node_id : value.allowed_nodes) {
    value.cpu_costs.push_back({"nominal", node_id, 100'000});
  }
  return value;
}

DependencyEdge edge(const std::string& id, const std::string& source,
                    const std::string& destination) {
  return {id, source, destination, 128, {{"nominal", 100, 1}}};
}

}

MappingProblem make_fixture(const Config& config) {
  if (config.middle_nodes < 4) {
    throw std::invalid_argument(
        "full mapping fixture requires at least four middle nodes");
  }
  if (config.fixture == FixtureKind::NoPath) {
    throw std::invalid_argument(
        "full mapping comparison supports sparse or dense fixtures");
  }
  auto problem = path_comparison::make_fixture(config);
  problem.scenarios = {{"nominal"}};
  for (auto& node : problem.nodes) {
    node.cpu_capacity_microcores = node_cpu_capacity;
    node.memory_capacity_bytes = node_memory_capacity;
  }
  for (auto& link : problem.links) {
    link.bandwidth_bytes_per_second = link_capacity;
  }
  problem.functions = {
      function("ingress", {"source"}),
      function("stage-a", {"middle-0", "middle-1"}),
      function("stage-b", {"middle-2", "middle-3"}),
      function("output", {"sink"}),
  };
  problem.edges = {
      edge("ingress-to-a", "ingress", "stage-a"),
      edge("a-to-output", "stage-a", "output"),
      edge("ingress-to-b", "ingress", "stage-b"),
      edge("b-to-output", "stage-b", "output"),
      edge("ingress-to-output", "ingress", "output"),
  };
  return problem;
}

}
