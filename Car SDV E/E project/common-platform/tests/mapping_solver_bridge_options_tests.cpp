#include "mapping_solver_bridge_options.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using zonalsdv::ee::solver_bridge::parse_options;
using zonalsdv::ee::solver_bridge::Mode;
using zonalsdv::ee::CfgrConflictGuidance;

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

bool rejects_out_of_range(std::vector<std::string> arguments) {
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  try {
    static_cast<void>(parse_options(static_cast<int>(argv.size()), argv.data()));
  } catch (const std::out_of_range&) {
    return true;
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

void test_local_search_profile_and_start_are_explicit() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments.insert(arguments.end(), {"--profile-local-search",
                                     "--search-start-node", "0",
                                     "--search-start-node", "1",
                                     "--search-start-node", "2",
                                     "--search-start-node", "3"});
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  check(options.profile_local_search &&
            options.search_start_nodes ==
                std::vector<std::size_t>({0, 1, 2, 3}),
        "C++ bridge parses opt-in profiling and an explicit search start");
}

void test_deterministic_multi_start_is_explicit_and_local_search_only() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments.push_back("--deterministic-multi-start");
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  auto rejected = sized_arguments();
  rejected.push_back("--deterministic-multi-start");
  auto conflicting = arguments;
  conflicting.insert(conflicting.end(), {"--search-start-node", "0"});

  check(options.deterministic_multi_start &&
            rejects_with(std::move(rejected), "require --local-search") &&
            rejects_with(std::move(conflicting), "cannot use"),
        "C++ bridge makes deterministic multi-start explicit and search-only");
}

void test_balanced_multi_start_is_a_distinct_explicit_strategy() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments.push_back("--balanced-deterministic-multi-start");
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  auto conflicting = arguments;
  conflicting.push_back("--deterministic-multi-start");
  auto explicit_start = arguments;
  explicit_start.insert(explicit_start.end(), {"--search-start-node", "0"});

  check(options.balanced_deterministic_multi_start &&
            !options.deterministic_multi_start &&
            rejects_with(std::move(conflicting), "cannot combine") &&
            rejects_with(std::move(explicit_start), "cannot use"),
        "C++ bridge exposes balanced allocation separately from greedy-share");
}

void test_adaptive_balanced_multi_start_is_explicit_and_exclusive() {
  auto arguments = sized_arguments();
  arguments[5] = "--local-search";
  arguments.push_back("--adaptive-balanced-deterministic-multi-start");
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  auto conflicting = arguments;
  conflicting.push_back("--balanced-deterministic-multi-start");
  auto explicit_start = arguments;
  explicit_start.insert(explicit_start.end(), {"--search-start-node", "0"});

  check(options.adaptive_balanced_deterministic_multi_start &&
            !options.balanced_deterministic_multi_start &&
            !options.deterministic_multi_start &&
            rejects_with(std::move(conflicting), "cannot combine") &&
            rejects_with(std::move(explicit_start), "cannot use"),
        "C++ bridge exposes adaptive balanced allocation as an opt-in strategy");
}

void test_search_policy_controls_are_explicit_and_default_off() {
  auto defaults = sized_arguments();
  defaults[5] = "--local-search";
  std::vector<char*> default_argv;
  for (auto& argument : defaults) default_argv.push_back(argument.data());
  const auto default_options =
      parse_options(static_cast<int>(default_argv.size()), default_argv.data());

  auto configured = defaults;
  configured.insert(configured.end(), {"--incremental-objective",
                                       "--max-three-function-move-combinations",
                                       "18446744073709551615",
                                       "--max-four-function-move-combinations",
                                       "2"});
  std::vector<char*> configured_argv;
  for (auto& argument : configured) configured_argv.push_back(argument.data());
  const auto configured_options = parse_options(
      static_cast<int>(configured_argv.size()), configured_argv.data());

  auto wrong_mode = sized_arguments();
  wrong_mode.push_back("--incremental-objective");
  auto zero_wrong_mode = sized_arguments();
  zero_wrong_mode.insert(zero_wrong_mode.end(),
                          {"--max-three-function-move-combinations", "0"});
  auto four_wrong_mode = sized_arguments();
  four_wrong_mode.insert(four_wrong_mode.end(),
                         {"--max-four-function-move-combinations", "0"});
  auto overflow = defaults;
  overflow.insert(overflow.end(),
                   {"--max-three-function-move-combinations",
                    "18446744073709551616"});
  auto negative = defaults;
  negative.insert(negative.end(),
                  {"--max-four-function-move-combinations", "-1"});
  auto negative_seed = defaults;
  negative_seed[11] = "-1";
  check(!default_options.incremental_objective_enabled &&
            default_options.maximum_three_function_move_combinations == 0 &&
            default_options.maximum_four_function_move_combinations == 0 &&
            configured_options.incremental_objective_enabled &&
            configured_options.maximum_three_function_move_combinations ==
                18'446'744'073'709'551'615ULL &&
            configured_options.maximum_four_function_move_combinations == 2 &&
            rejects_with(std::move(wrong_mode), "require --local-search") &&
            rejects_with(std::move(zero_wrong_mode), "require --local-search") &&
             rejects_with(std::move(four_wrong_mode), "require --local-search") &&
             rejects_out_of_range(std::move(overflow)) &&
             rejects_with(std::move(negative), "invalid integer") &&
             rejects_with(std::move(negative_seed), "invalid integer"),
        "C++ bridge defaults search-policy controls off and parses opt-in values");
}

void test_greedy_path_budget_is_explicit_and_mode_scoped() {
  auto arguments = sized_arguments();
  arguments[5] = "--greedy";
  arguments.insert(arguments.end(),
                   {"--max-path-exploration-steps", "12345"});
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  auto wrong_mode = sized_arguments();
  wrong_mode.insert(wrong_mode.end(),
                    {"--max-path-exploration-steps", "1"});

  check(options.mode == Mode::Greedy &&
            options.maximum_path_exploration_steps == 12'345 &&
            rejects_with(std::move(wrong_mode), "requires --greedy"),
        "C++ bridge scopes the explicit path budget to Greedy mode");
}

void test_end_to_end_budget_is_additive_and_search_scoped() {
  auto arguments = sized_arguments();
  arguments[5] = "--oracle";
  arguments.insert(arguments.end(), {"--max-end-to-end-time-ms", "500"});
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options =
      parse_options(static_cast<int>(argv.size()), argv.data());
  auto wrong_mode = sized_arguments();
  wrong_mode.insert(wrong_mode.end(),
                    {"--max-end-to-end-time-ms", "500"});

  check(options.maximum_end_to_end_time_ms == 500 &&
            options.maximum_wall_time_ms == 30'000 &&
            rejects_with(std::move(wrong_mode), "search modes"),
        "C++ bridge parses an additive search-scoped end-to-end budget");
}

void test_cfgr_multi_controls_are_explicit_and_mode_scoped() {
  auto arguments = sized_arguments();
  arguments[5] = "--cfgr-multi";
  arguments.insert(arguments.end(),
                   {"--max-cfgr-function-groups", "17",
                    "--max-cfgr-assignment-candidates", "19",
                    "--max-cfgr-route-candidate-evaluations", "23",
                    "--max-cfgr-group-size", "2",
                    "--cfgr-conflict-guidance", "validation-only",
                    "--cfgr-no-incremental-objective", "--cfgr-reuse-input-validation",
                    "--cfgr-candidate-cache-capacity", "42",
                    "--cfgr-adaptive-partial-validation", "--cfgr-dependency-partial-validation"});
  std::vector<char*> argv;
  for (auto& argument : arguments) argv.push_back(argument.data());
  const auto options = parse_options(static_cast<int>(argv.size()), argv.data());
  auto wrong_mode = sized_arguments();
  wrong_mode.insert(wrong_mode.end(), {"--cfgr-reuse-input-validation"});
  auto original_wrong_mode = sized_arguments();
  original_wrong_mode.insert(original_wrong_mode.end(), {"--max-cfgr-group-size", "2"});
  auto cache_wrong_mode = sized_arguments();
  cache_wrong_mode.insert(cache_wrong_mode.end(), {"--cfgr-candidate-cache-capacity", "4"});
  auto partial_wrong_mode = sized_arguments();
  partial_wrong_mode.insert(partial_wrong_mode.end(), {"--cfgr-adaptive-partial-validation"});
  auto dependency_wrong_mode = sized_arguments();
  dependency_wrong_mode.insert(dependency_wrong_mode.end(), {"--cfgr-dependency-partial-validation"});
  check(options.mode == Mode::CfgrMulti &&
            options.maximum_cfgr_function_groups == 17 &&
            options.maximum_cfgr_assignment_candidates == 19 &&
            options.maximum_cfgr_route_candidate_evaluations == 23 &&
            options.maximum_cfgr_group_size == 2 &&
            options.cfgr_conflict_guidance == CfgrConflictGuidance::ValidationOnly &&
            !options.cfgr_incremental_objective_enabled &&
            options.cfgr_input_validation_reuse_enabled &&
            options.cfgr_candidate_cache_capacity == 42 &&
            options.cfgr_adaptive_partial_validation_enabled &&
            options.cfgr_dependency_partial_validation_enabled &&
            rejects_with(std::move(original_wrong_mode), "require --cfgr-multi") &&
            rejects_with(std::move(cache_wrong_mode), "require --cfgr-multi") &&
            rejects_with(std::move(partial_wrong_mode), "require --cfgr-multi") &&
            rejects_with(std::move(dependency_wrong_mode), "require --cfgr-multi") &&
            rejects_with(std::move(wrong_mode), "require --cfgr-multi"),
        "C++ bridge parses explicit bounded CFGR multi ablations");
}

void test_cfgr_guidance_names_and_incremental_conflicts() {
  const std::vector<std::string> values{
      "off", "structural", "validation-only", "validation-and-structural", "validation"};
  const std::vector<CfgrConflictGuidance> expected{
      CfgrConflictGuidance::Disabled, CfgrConflictGuidance::StructuralOnly,
      CfgrConflictGuidance::ValidationOnly,
      CfgrConflictGuidance::ValidationAndStructural,
      CfgrConflictGuidance::ValidationAndStructural};
  bool guidance_ok = true;
  for (std::size_t index = 0; index < values.size(); ++index) {
    auto arguments = sized_arguments();
    arguments[5] = "--cfgr-multi";
    arguments.insert(arguments.end(), {"--cfgr-conflict-guidance", values[index]});
    std::vector<char*> argv;
    for (auto& argument : arguments) argv.push_back(argument.data());
    guidance_ok = guidance_ok &&
                  parse_options(static_cast<int>(argv.size()), argv.data())
                          .cfgr_conflict_guidance == expected[index];
  }
  auto conflicting = sized_arguments();
  conflicting[5] = "--cfgr-multi";
  conflicting.insert(conflicting.end(), {"--cfgr-incremental-objective",
                                         "--cfgr-no-incremental-objective"});
  check(guidance_ok &&
            rejects_with(std::move(conflicting), "conflicting CFGR incremental"),
        "C++ bridge distinguishes all guidance modes and rejects incremental conflicts");
}

}

int main() {
  test_duplicate_singletons_are_rejected();
  test_holdout_local_search_is_rejected();
  test_local_search_wall_budget_is_parsed();
  test_local_search_profile_and_start_are_explicit();
  test_deterministic_multi_start_is_explicit_and_local_search_only();
  test_balanced_multi_start_is_a_distinct_explicit_strategy();
  test_adaptive_balanced_multi_start_is_explicit_and_exclusive();
  test_search_policy_controls_are_explicit_and_default_off();
  test_greedy_path_budget_is_explicit_and_mode_scoped();
  test_end_to_end_budget_is_additive_and_search_scoped();
  test_cfgr_multi_controls_are_explicit_and_mode_scoped();
  test_cfgr_guidance_names_and_incremental_conflicts();
  return failures == 0 ? 0 : 1;
}
