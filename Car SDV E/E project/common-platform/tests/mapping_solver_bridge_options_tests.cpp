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

bool rejects(std::vector<std::string> arguments) {
  std::vector<char*> argv;
  argv.reserve(arguments.size());
  for (auto& argument : arguments) argv.push_back(argument.data());
  try {
    static_cast<void>(parse_options(static_cast<int>(argv.size()), argv.data()));
  } catch (const std::invalid_argument& error) {
    return std::string{error.what()}.find("duplicate option") != std::string::npos;
  }
  return false;
}

bool rejects_with(std::vector<std::string> arguments,
                  const std::string& expected) {
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  try {
    static_cast<void>(parse_options(static_cast<int>(argv.size()), argv.data()));
  } catch (const std::invalid_argument& error) {
    return std::string{error.what()}.find(expected) != std::string::npos;
  }
  return false;
}

std::vector<std::string> sized_arguments() {
  return {"mapping_solver_bridge", "--fixture", "sized", "--objective",
          "nominal", "--emit-model", "--functions", "4", "--partition",
          "train", "--seed", "101", "--scenario-weight", "1",
          "--cpu-weight", "10", "--traffic-weight", "1", "--cpu-scale-ppm",
          "1000000", "--traffic-scale-bytes-per-second", "1000000"};
}

void test_duplicate_singletons_are_rejected() {
  auto duplicate_fixture = sized_arguments();
  duplicate_fixture.insert(duplicate_fixture.end(), {"--fixture", "sized"});
  auto duplicate_partition = sized_arguments();
  duplicate_partition.insert(duplicate_partition.end(),
                             {"--partition", "validation"});
  auto duplicate_limit = sized_arguments();
  duplicate_limit.insert(duplicate_limit.end(), {"--max-routes", "1",
                                                 "--max-routes", "2"});
  check(rejects(std::move(duplicate_fixture)) &&
            rejects(std::move(duplicate_partition)) &&
            rejects(std::move(duplicate_limit)),
        "C++ bridge rejects duplicate singleton options");
}

void test_holdout_local_search_is_rejected() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments[9] = "holdout";
  check(rejects_with(std::move(arguments), "evaluation-only"),
        "C++ bridge rejects local-search optimization on holdout");
}

void test_local_search_wall_budget_is_parsed() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments.insert(arguments.end(), {"--max-wall-time-ms", "1234"});
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  check(options.maximum_wall_time_ms == 1234,
        "C++ bridge parses the explicit local-search wall budget");
}

}

int main() {
  test_duplicate_singletons_are_rejected();
  test_holdout_local_search_is_rejected();
  test_local_search_wall_budget_is_parsed();
  return failures == 0 ? 0 : 1;
}
