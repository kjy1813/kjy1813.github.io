#include "ee/mapping_benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <deque>
#include <utility>

namespace zonalsdv::ee::benchmark {
namespace {

constexpr std::uint64_t node_cpu_capacity = 800'000;
constexpr std::uint64_t node_memory_capacity = 200;
constexpr std::uint64_t link_capacity = 200'000;

NodeSpec node(const std::string& id) {
  return {id, node_cpu_capacity, node_memory_capacity, {}, {},
          "logical-" + id};
}

void add_bidirectional_link(MappingProblem& problem, const std::string& left,
                            const std::string& right) {
  problem.links.push_back(
      {left + "-to-" + right, left, right, link_capacity});
  problem.links.push_back(
      {right + "-to-" + left, right, left, link_capacity});
}

FunctionSpec function(const std::string& id,
                      const std::vector<std::string>& allowed_nodes,
                      const std::uint64_t steady_cost,
                      const std::uint64_t perception_cost,
                      const std::uint64_t logging_cost,
                      const std::vector<FunctionPeriod>& periods) {
  FunctionSpec value{id, 400'000, 64, allowed_nodes, {}, "", periods, {}};
  for (const auto& node_id : allowed_nodes) {
    value.cpu_costs.push_back({"steady", node_id, steady_cost});
    value.cpu_costs.push_back(
        {"perception-burst", node_id, perception_cost});
    value.cpu_costs.push_back({"logging-burst", node_id, logging_cost});
  }
  return value;
}

std::vector<std::string> shortest_route(const MappingProblem& problem,
                                        const std::string& source,
                                        const std::string& destination) {
  if (source == destination) return {};
  std::vector<bool> discovered(problem.nodes.size(), false);
  std::vector<std::size_t> predecessor_node(problem.nodes.size());
  std::vector<std::size_t> predecessor_link(problem.nodes.size());
  std::deque<std::size_t> frontier;
  const auto source_index = static_cast<std::size_t>(
      std::find_if(problem.nodes.begin(), problem.nodes.end(),
                   [&](const NodeSpec& value) { return value.id == source; }) -
      problem.nodes.begin());
  const auto destination_index = static_cast<std::size_t>(
      std::find_if(problem.nodes.begin(), problem.nodes.end(),
                   [&](const NodeSpec& value) {
                     return value.id == destination;
                   }) -
      problem.nodes.begin());
  discovered[source_index] = true;
  frontier.push_back(source_index);
  while (!frontier.empty() && !discovered[destination_index]) {
    const auto current = frontier.front();
    frontier.pop_front();
    for (std::size_t link_index = 0; link_index < problem.links.size();
         ++link_index) {
      const auto& link = problem.links[link_index];
      if (link.source_node_id != problem.nodes[current].id) continue;
      const auto next = static_cast<std::size_t>(
          std::find_if(problem.nodes.begin(), problem.nodes.end(),
                       [&](const NodeSpec& value) {
                         return value.id == link.destination_node_id;
                       }) -
          problem.nodes.begin());
      if (discovered[next]) continue;
      discovered[next] = true;
      predecessor_node[next] = current;
      predecessor_link[next] = link_index;
      frontier.push_back(next);
    }
  }
  std::vector<std::string> reversed;
  for (auto current = destination_index; current != source_index;
       current = predecessor_node[current]) {
    reversed.push_back(problem.links[predecessor_link[current]].id);
  }
  std::reverse(reversed.begin(), reversed.end());
  return reversed;
}

FunctionMapping manual_mapping(const MappingProblem& problem) {
  FunctionMapping mapping;
  for (const auto& function_spec : problem.functions) {
    mapping.assignments.push_back(
        {function_spec.id, function_spec.allowed_nodes.front()});
  }
  const auto assigned_node = [&](const std::string& function_id) {
    const auto assignment = std::find_if(
        mapping.assignments.begin(), mapping.assignments.end(),
        [&](const FunctionAssignment& value) {
          return value.function_id == function_id;
        });
    return assignment->node_id;
  };
  for (const auto& edge : problem.edges) {
    mapping.routes.push_back(
        {edge.id, shortest_route(problem, assigned_node(edge.source_function_id),
                                 assigned_node(edge.destination_function_id))});
  }
  return mapping;
}

Fixture finish_fixture(std::string topology_id, std::string description,
                       MappingProblem problem) {
  problem.scenarios = {{"steady"}, {"perception-burst"}, {"logging-burst"}};
  const std::vector<FunctionPeriod> regular_periods = {
      {"steady", 1'000'000}, {"perception-burst", 1'000'000},
      {"logging-burst", 1'000'000}};
  problem.functions = {
      function("camera-capture", problem.functions[0].allowed_nodes, 100'000,
               120'000, 100'000,
               {{"steady", 1'000'000}, {"perception-burst", 500'000},
                {"logging-burst", 1'000'000}}),
      function("object-fusion", problem.functions[1].allowed_nodes, 150'000,
               220'000, 150'000,
               {{"steady", 1'000'000}, {"perception-burst", 500'000},
                {"logging-burst", 1'000'000}}),
      function("motion-control", problem.functions[2].allowed_nodes, 100'000,
               120'000, 100'000, regular_periods),
      function("event-logger", problem.functions[3].allowed_nodes, 50'000,
               50'000, 180'000,
               {{"steady", 1'000'000}, {"perception-burst", 2'000'000},
                {"logging-burst", 500'000}}),
  };
  problem.edges = {
      {"capture-to-fusion", "camera-capture", "object-fusion", 200,
       {{"steady", 100, 1}, {"perception-burst", 500, 1},
        {"logging-burst", 100, 1}}},
      {"fusion-to-control", "object-fusion", "motion-control", 64,
       {{"steady", 200, 1}, {"perception-burst", 400, 1},
        {"logging-burst", 200, 1}}},
      {"fusion-to-logger", "object-fusion", "event-logger", 128,
       {{"steady", 50, 1}, {"perception-burst", 50, 1},
        {"logging-burst", 400, 1}}},
  };
  Fixture fixture{std::move(topology_id), std::move(description),
                  std::move(problem), {}, 0, 0, 0};
  fixture.manual_mapping = manual_mapping(fixture.problem);
  for (const auto& value : fixture.problem.nodes) {
    fixture.total_cpu_capacity_microcores += value.cpu_capacity_microcores;
    fixture.total_memory_capacity_bytes += value.memory_capacity_bytes;
  }
  for (const auto& value : fixture.problem.links) {
    fixture.total_directed_link_capacity_bytes_per_second +=
        value.bandwidth_bytes_per_second;
  }
  return fixture;
}

}

SearchBounds search_bounds() noexcept {
  return {{100'000}, {16, 16, 1'000'000}};
}

std::vector<Fixture> make_fixtures() {
  MappingProblem distributed;
  distributed.nodes = {node("dist-ecu-0"), node("dist-ecu-1"),
                       node("dist-ecu-2"), node("dist-ecu-3"),
                       node("dist-ecu-4")};
  for (std::size_t index = 0; index + 1 < distributed.nodes.size(); ++index) {
    add_bidirectional_link(distributed, distributed.nodes[index].id,
                           distributed.nodes[index + 1].id);
  }
  distributed.functions.resize(4);
  distributed.functions[0].allowed_nodes = {"dist-ecu-0", "dist-ecu-1"};
  distributed.functions[1].allowed_nodes = {"dist-ecu-1", "dist-ecu-2"};
  distributed.functions[2].allowed_nodes = {"dist-ecu-2", "dist-ecu-3"};
  distributed.functions[3].allowed_nodes = {"dist-ecu-3", "dist-ecu-4"};

  MappingProblem domain;
  domain.nodes = {node("sensor-domain"), node("adas-domain"),
                  node("control-domain"), node("body-domain"),
                  node("domain-hub")};
  for (std::size_t index = 0; index + 1 < domain.nodes.size(); ++index) {
    add_bidirectional_link(domain, domain.nodes[index].id, "domain-hub");
  }
  domain.functions.resize(4);
  domain.functions[0].allowed_nodes = {"sensor-domain", "domain-hub"};
  domain.functions[1].allowed_nodes = {"adas-domain", "domain-hub"};
  domain.functions[2].allowed_nodes = {"control-domain", "domain-hub"};
  domain.functions[3].allowed_nodes = {"body-domain", "domain-hub"};

  MappingProblem zonal;
  zonal.nodes = {node("front-zone"), node("rear-zone"), node("cabin-zone"),
                 node("central-primary"), node("central-secondary")};
  add_bidirectional_link(zonal, "central-primary", "central-secondary");
  add_bidirectional_link(zonal, "central-primary", "front-zone");
  add_bidirectional_link(zonal, "central-primary", "rear-zone");
  add_bidirectional_link(zonal, "central-secondary", "cabin-zone");
  zonal.functions.resize(4);
  zonal.functions[0].allowed_nodes = {"front-zone", "central-primary"};
  zonal.functions[1].allowed_nodes = {"central-primary", "central-secondary"};
  zonal.functions[2].allowed_nodes = {"rear-zone", "central-primary"};
  zonal.functions[3].allowed_nodes = {"cabin-zone", "central-secondary"};

  return {
      finish_fixture("distributed", "five peer ECUs on a bidirectional chain",
                     std::move(distributed)),
      finish_fixture("domain", "four domain leaves around one shared hub",
                     std::move(domain)),
      finish_fixture("zonal", "three zone leaves on a dual-central tree",
                     std::move(zonal)),
  };
}

RunResult run(const Fixture& fixture, const Strategy strategy) {
  const auto bounds = search_bounds();
  const auto before = std::chrono::steady_clock::now();
  MappingCandidateResult candidate;
  switch (strategy) {
    case Strategy::Manual:
      candidate = manual_mapping_candidate(fixture.problem,
                                            fixture.manual_mapping);
      break;
    case Strategy::CapacityAware:
      candidate = capacity_aware_greedy_mapping(fixture.problem, bounds.greedy);
      break;
    case Strategy::CommunicationAware:
      candidate =
          communication_aware_greedy_mapping(fixture.problem, bounds.greedy);
      break;
    case Strategy::ExhaustiveOracle:
      candidate = exhaustive_mapping_oracle(fixture.problem, bounds.exhaustive);
      break;
  }
  const auto after = std::chrono::steady_clock::now();
  std::optional<MappingMetrics> metrics;
  if (candidate.mapping.has_value()) {
    metrics = evaluate_mapping_cost(fixture.problem, *candidate.mapping).metrics;
  }
  return {fixture.topology_id,
          strategy,
          std::move(candidate),
          std::move(metrics),
          static_cast<std::uint64_t>(
              std::chrono::duration_cast<std::chrono::nanoseconds>(after - before)
                  .count())};
}

const char* strategy_name(const Strategy strategy) noexcept {
  switch (strategy) {
    case Strategy::Manual:
      return "manual";
    case Strategy::CapacityAware:
      return "capacity-aware";
    case Strategy::CommunicationAware:
      return "communication-aware";
    case Strategy::ExhaustiveOracle:
      return "exhaustive-oracle";
  }
  return "unknown";
}

const char* candidate_status_name(const MappingCandidateStatus status) noexcept {
  switch (status) {
    case MappingCandidateStatus::CandidateFound:
      return "CandidateFound";
    case MappingCandidateStatus::InvalidProblem:
      return "InvalidProblem";
    case MappingCandidateStatus::InvalidManualCandidate:
      return "InvalidManualCandidate";
    case MappingCandidateStatus::HeuristicNoCandidateFound:
      return "HeuristicNoCandidateFound";
    case MappingCandidateStatus::SearchLimitReached:
      return "SearchLimitReached";
    case MappingCandidateStatus::ExhaustiveNoFeasibleMapping:
      return "ExhaustiveNoFeasibleMapping";
  }
  return "Unknown";
}

const char* validation_status_name(
    const MappingValidationStatus status) noexcept {
  switch (status) {
    case MappingValidationStatus::InvalidModel:
      return "InvalidModel";
    case MappingValidationStatus::InvalidMapping:
      return "InvalidMapping";
    case MappingValidationStatus::InfeasibleMapping:
      return "InfeasibleMapping";
    case MappingValidationStatus::Feasible:
      return "Feasible";
  }
  return "Unknown";
}

}
