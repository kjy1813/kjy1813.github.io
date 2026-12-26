#include "mapping_solver_bridge_options.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using zonalsdv::ee::solver_bridge::parse_options;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

std::vector<std::string> arguments(const std::string& partition = "train") {
  return {
      "mapping_solver_bridge", "--fixture", "diversified", "--objective",
      "nominal", "--emit-model", "--functions", "4", "--ecus", "3",
      "--options-per-function", "2", "--scenario-count", "2",
      "--max-fan-out", "2", "--colocate-pairs", "1",
      "--separate-node-pairs", "1", "--separate-domain-pairs", "0",
      "--node-cpu-capacity-microcores", "1000000",
      "--node-memory-capacity-bytes", "256",
      "--link-capacity-bytes-per-second", "1000000", "--partition",
      partition, "--seed", "101", "--scenario-weight", "1",
      "--cpu-weight", "10", "--traffic-weight", "1", "--cpu-scale-ppm",
      "1000000", "--traffic-scale-bytes-per-second", "1000000"};
}

bool rejects_with(std::vector<std::string> values,
                  const std::string& expected) {
  std::vector<char*> argv;
  for (auto& value : values) argv.push_back(value.data());
  try {
    static_cast<void>(parse_options(static_cast<int>(argv.size()), argv.data()));
  } catch (const std::invalid_argument& error) {
    return std::string{error.what()}.find(expected) != std::string::npos;
  }
  return false;
}

void test_explicit_controls_are_parsed() {
  auto values = arguments();
  std::vector<char*> argv;
  for (auto& value : values) argv.push_back(value.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  const auto& config = *options.diversified;
  check(config.function_count == 4 && config.node_count == 3 &&
            config.options_per_function == 2 && config.scenario_count == 2 &&
            config.maximum_fan_out == 2 && config.colocate_pair_count == 1 &&
            config.separate_node_pair_count == 1 &&
            config.separate_domain_pair_count == 0 &&
            config.node_cpu_capacity_microcores == 1'000'000 &&
            config.node_memory_capacity_bytes == 256 &&
            config.link_capacity_bytes_per_second == 1'000'000,
        "diversified CLI parses every requested dimension explicitly");
}

void test_holdout_optimization_is_rejected() {
  auto values = arguments("holdout");
  values[5] = "--local-search";
  check(rejects_with(std::move(values), "evaluation-only"),
        "diversified holdout remains evaluation-only");
}

void test_holdout_greedy_is_rejected() {
  auto values = arguments("holdout");
  values[5] = "--greedy";
  check(rejects_with(std::move(values), "evaluation-only"),
        "diversified holdout rejects Greedy optimization");
}

void test_family_specific_controls_do_not_cross_fixture_contracts() {
  auto values = arguments();
  values[2] = "sized";
  check(rejects_with(std::move(values), "require --fixture diversified"),
        "diversified controls cannot mutate sized-v1");
}

}

int main() {
  test_explicit_controls_are_parsed();
  test_holdout_optimization_is_rejected();
  test_holdout_greedy_is_rejected();
  test_family_specific_controls_do_not_cross_fixture_contracts();
  return failures == 0 ? 0 : 1;
}
