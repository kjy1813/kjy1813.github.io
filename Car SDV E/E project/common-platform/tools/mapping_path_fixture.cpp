#include "mapping_path_comparison.hpp"

#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace zonalsdv::ee::path_comparison {
namespace {

void add_node(MappingProblem& problem, const std::string& id) {
  problem.nodes.push_back({id, 1, 1, {}, {}, "fixture-" + id});
}

void add_link(MappingProblem& problem, const std::string& source,
              const std::string& destination) {
  problem.links.push_back(
      {source + "-to-" + destination, source, destination, 1});
}

std::vector<std::string> middle_node_order(const Config& config) {
  std::vector<std::string> nodes;
  for (std::size_t index = 0; index < config.middle_nodes; ++index) {
    nodes.push_back("middle-" + std::to_string(index));
  }
  std::mt19937_64 generator(config.seed);
  for (std::size_t remaining = nodes.size(); remaining > 1; --remaining) {
    const auto selected = static_cast<std::size_t>(generator() % remaining);
    std::swap(nodes[remaining - 1], nodes[selected]);
  }
  return nodes;
}

void validate_config(const Config& config) {
  if (config.middle_nodes == 0 ||
      config.middle_nodes > maximum_middle_nodes) {
    throw std::invalid_argument("middle_nodes is outside the fixture bound");
  }
  if (config.maximum_reference_paths > maximum_reference_path_limit ||
      config.maximum_guard_steps > maximum_exploration_step_limit ||
      config.maximum_bfs_steps > maximum_exploration_step_limit) {
    throw std::invalid_argument("search limit exceeds the harness hard bound");
  }
}

}

MappingProblem make_fixture(const Config& config) {
  validate_config(config);
  MappingProblem problem;
  add_node(problem, "source");
  const auto middle = middle_node_order(config);
  for (std::size_t index = 0; index < config.middle_nodes; ++index) {
    add_node(problem, "middle-" + std::to_string(index));
  }
  if (config.fixture == FixtureKind::Sparse) add_node(problem, "dead-end");
  add_node(problem, "sink");

  if (config.fixture == FixtureKind::Dense) {
    for (const auto& node : middle) add_link(problem, "source", node);
    for (const auto& source : middle) {
      for (const auto& destination : middle) {
        if (source != destination) add_link(problem, source, destination);
      }
    }
    for (const auto& node : middle) add_link(problem, node, "sink");
    return problem;
  }

  add_link(problem, "source", middle.front());
  for (std::size_t index = 0; index + 1 < middle.size(); ++index) {
    add_link(problem, middle[index], middle[index + 1]);
  }
  if (config.fixture == FixtureKind::Sparse) {
    add_link(problem, middle.back(), "sink");
    add_link(problem, "source", "dead-end");
    add_link(problem, "dead-end", "source");
  } else {
    add_link(problem, "sink", "source");
  }
  return problem;
}

const char* fixture_name(const FixtureKind fixture) noexcept {
  switch (fixture) {
    case FixtureKind::Sparse:
      return "sparse";
    case FixtureKind::Dense:
      return "dense";
    case FixtureKind::NoPath:
      return "no-path";
  }
  return "unknown";
}

const char* run_order_name(const RunOrder order) noexcept {
  return order == RunOrder::ReferenceFirst ? "reference-first" : "bfs-first";
}

const char* guard_status_name(const GuardStatus status) noexcept {
  switch (status) {
    case GuardStatus::Complete:
      return "Complete";
    case GuardStatus::PathLimitReached:
      return "PathLimitReached";
    case GuardStatus::StepLimitReached:
      return "StepLimitReached";
  }
  return "Unknown";
}

const char* search_status_name(const SearchStatus status) noexcept {
  switch (status) {
    case SearchStatus::NotRun:
      return "NotRun";
    case SearchStatus::PathFound:
      return "PathFound";
    case SearchStatus::NoPath:
      return "NoPath";
    case SearchStatus::StepLimitReached:
      return "StepLimitReached";
  }
  return "Unknown";
}

}
