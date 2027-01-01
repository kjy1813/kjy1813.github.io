#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_generated.hpp"
#include "mapping_solver_bridge_multi_start_options.hpp"

#include <cstddef>
#include <iostream>
#include <limits>
#include <optional>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace zonalsdv::ee::solver_bridge {
namespace {

std::uint64_t parse_unsigned(const std::string& text) {
  if (text.empty() || text.find_first_not_of("0123456789") !=
                          std::string::npos) {
    throw std::invalid_argument("invalid integer");
  }
  std::size_t parsed = 0;
  const auto value = std::stoull(text, &parsed);
  if (parsed != text.size()) throw std::invalid_argument("invalid integer");
  return value;
}

std::size_t parse_size(const std::string& text) {
  const auto value = parse_unsigned(text);
  if (value > std::numeric_limits<std::size_t>::max()) {
    throw std::out_of_range("size");
  }
  return static_cast<std::size_t>(value);
}

SolverObjectiveKind parse_objective(const std::string_view value) {
  if (value == "nominal") return SolverObjectiveKind::NominalWeightedMean;
  if (value == "robust") return SolverObjectiveKind::RobustWorst;
  throw std::invalid_argument("unknown objective");
}

void set_mode(std::optional<Mode>& destination, const Mode mode) {
  if (destination.has_value()) {
    throw std::invalid_argument("exactly one mode is required");
  }
  destination = mode;
}

}

void usage(std::ostream& output) {
  output << "Usage: mapping_solver_bridge --fixture "
             "tradeoff|constraints|infeasible|control-ids|chained|cpu-dependency|sized|diversified "
             "--objective nominal|robust "
             "(--emit-model | --oracle | --local-search | --greedy | "
             "--validate-candidate "
             "[--assignment-node INDEX ...] [--route-candidate INDEX ...]) "
             "[--max-assignments N] [--max-routes N] "
               "[--max-candidate-evaluations N] "
                 "[--max-local-search-iterations N] [--max-wall-time-ms N] "
                 "[--max-end-to-end-time-ms N] "
                "[--max-path-exploration-steps N] "
                  "[--max-three-function-move-combinations N] "
                  "[--max-four-function-move-combinations N] "
                  "[--cfgr-multi --max-cfgr-function-groups N "
                  "--max-cfgr-assignment-candidates N "
                  "--max-cfgr-route-candidate-evaluations N "
                  "--max-cfgr-group-size N "
                  "--cfgr-conflict-guidance off|structural|validation-only|validation-and-structural "
                  "--cfgr-incremental-objective|--cfgr-no-incremental-objective "
                  "--cfgr-reuse-input-validation --cfgr-candidate-cache-capacity N "
                  "--cfgr-adaptive-partial-validation --cfgr-dependency-partial-validation "
                  "--cfgr-ace --cfgr-ace-adaptive --cfgr-ace-no-fusion "
                  "--cfgr-ace-cpu --cfgr-ace-memory --cfgr-ace-affinity "
                  "--cfgr-ace-relations --cfgr-ace-deadline] "
                 "[--incremental-objective] [--profile-local-search] "
                 "[--deterministic-multi-start | "
               "--balanced-deterministic-multi-start | "
               "--adaptive-balanced-deterministic-multi-start] "
               "[--search-start-node INDEX ...]\n"
            "Sized fixture options: --functions 4|8|16|32|64 "
            "--partition train|validation|holdout --seed N --scenario-weight N "
            "--cpu-weight N --traffic-weight N --cpu-scale-ppm N "
             "--traffic-scale-bytes-per-second N\n";
  output << "Diversified fixture additional options: --ecus 3..8 "
             "--options-per-function N --scenario-count 1..8 "
             "--max-fan-out 1..8 --colocate-pairs N "
             "--separate-node-pairs N --separate-domain-pairs N "
             "--node-cpu-capacity-microcores N "
             "--node-memory-capacity-bytes N "
             "--link-capacity-bytes-per-second N\n";
}

Options parse_options(const int argc, char** argv) {
  std::optional<std::string> fixture;
  std::optional<SolverObjectiveKind> objective;
  std::optional<Mode> mode;
  GeneratedFixtureValues generated;
  Options options;
  std::set<std::string> seen;
  for (int index = 1; index < argc; ++index) {
    const std::string_view option{argv[index]};
    if (option == "--help") {
      usage(std::cout);
      throw std::invalid_argument("");
    }
    if (option == "--profile-local-search") {
      if (options.profile_local_search) {
        throw std::invalid_argument("duplicate option: --profile-local-search");
      }
      options.profile_local_search = true;
      continue;
    }
    if (option == "--incremental-objective") {
      if (options.incremental_objective_enabled) {
        throw std::invalid_argument(
            "duplicate option: --incremental-objective");
      }
      options.incremental_objective_enabled = true;
      continue;
    }
    if (option == "--cfgr-dependency-partial-validation") {
      if (!seen.insert(std::string{option}).second)
        throw std::invalid_argument("duplicate option: " + std::string{option});
      options.cfgr_dependency_partial_validation_enabled = true;
      continue;
    }
    if (option == "--cfgr-ace" || option == "--cfgr-ace-adaptive" || option == "--cfgr-ace-no-fusion" ||
        option == "--cfgr-ace-cpu" || option == "--cfgr-ace-memory" || option == "--cfgr-ace-affinity" ||
        option == "--cfgr-ace-relations" || option == "--cfgr-ace-deadline") {
      if (!seen.insert(std::string{option}).second)
        throw std::invalid_argument("duplicate option: " + std::string{option});
      if (option == "--cfgr-ace") options.cfgr_ace_enabled = true;
      else if (option == "--cfgr-ace-adaptive") options.cfgr_ace_adaptive = true;
      else if (option == "--cfgr-ace-no-fusion") options.cfgr_ace_no_fusion = true;
      else if (option == "--cfgr-ace-cpu") options.cfgr_ace_cpu = true;
      else if (option == "--cfgr-ace-memory") options.cfgr_ace_memory = true;
      else if (option == "--cfgr-ace-affinity") options.cfgr_ace_affinity = true;
      else if (option == "--cfgr-ace-relations") options.cfgr_ace_relations = true;
      else options.cfgr_ace_deadline = true;
      continue;
    }
    if (option == "--cfgr-adaptive-partial-validation") {
      if (!seen.insert(std::string{option}).second)
        throw std::invalid_argument("duplicate option: " + std::string{option});
      options.cfgr_adaptive_partial_validation_enabled = true;
      continue;
    }
    if (option == "--cfgr-reuse-input-validation") {
      if (!seen.insert(std::string{option}).second)
        throw std::invalid_argument("duplicate option: " + std::string{option});
      options.cfgr_input_validation_reuse_enabled = true;
      continue;
    }
    if (option == "--cfgr-incremental-objective" ||
        option == "--cfgr-no-incremental-objective") {
      if (!seen.insert(std::string{option}).second) {
        throw std::invalid_argument("duplicate option: " + std::string{option});
      }
      const auto opposite = option == "--cfgr-incremental-objective"
                                ? "--cfgr-no-incremental-objective"
                                : "--cfgr-incremental-objective";
      if (seen.count(opposite) != 0) {
        throw std::invalid_argument(
            "conflicting CFGR incremental-objective options");
      }
      options.cfgr_incremental_objective_enabled =
          option == "--cfgr-incremental-objective";
      continue;
    }
    if (parse_multi_start_flag(option, options)) continue;
    if (option == "--emit-model" || option == "--validate-candidate" ||
        option == "--oracle" || option == "--local-search" ||
        option == "--greedy" || option == "--cfgr-multi") {
      set_mode(mode, option == "--emit-model"       ? Mode::EmitModel
                     : option == "--validate-candidate"
                          ? Mode::ValidateCandidate
                     : option == "--oracle" ? Mode::Oracle
                      : option == "--local-search" ? Mode::LocalSearch
                      : option == "--greedy" ? Mode::Greedy
                                             : Mode::CfgrMulti);
      continue;
    }
    if (option != "--assignment-node" && option != "--route-candidate" &&
        option != "--search-start-node" &&
        !seen.insert(std::string{option}).second) {
      throw std::invalid_argument("duplicate option: " + std::string{option});
    }
    if (index + 1 == argc) {
      throw std::invalid_argument(std::string(option) + " requires a value");
    }
    const std::string value{argv[++index]};
    if (option == "--fixture") fixture = value;
    else if (option == "--objective") objective = parse_objective(value);
    else if (option == "--assignment-node")
      options.assignment_nodes.push_back(parse_size(value));
    else if (option == "--route-candidate")
      options.route_candidates.push_back(parse_size(value));
    else if (option == "--search-start-node")
      options.search_start_nodes.push_back(parse_size(value));
    else if (option == "--max-assignments")
      options.maximum_assignments = parse_unsigned(value);
    else if (option == "--max-routes")
      options.maximum_routes = parse_unsigned(value);
    else if (option == "--max-candidate-evaluations")
      options.maximum_candidate_evaluations = parse_unsigned(value);
    else if (option == "--max-local-search-iterations")
      options.maximum_local_search_iterations = parse_unsigned(value);
    else if (option == "--max-path-exploration-steps")
      options.maximum_path_exploration_steps = parse_unsigned(value);
    else if (option == "--max-three-function-move-combinations")
      options.maximum_three_function_move_combinations = parse_unsigned(value);
    else if (option == "--max-four-function-move-combinations")
      options.maximum_four_function_move_combinations = parse_unsigned(value);
    else if (option == "--max-cfgr-function-groups")
      options.maximum_cfgr_function_groups = parse_unsigned(value);
    else if (option == "--max-cfgr-assignment-candidates")
      options.maximum_cfgr_assignment_candidates = parse_unsigned(value);
    else if (option == "--max-cfgr-route-candidate-evaluations")
      options.maximum_cfgr_route_candidate_evaluations = parse_unsigned(value);
    else if (option == "--max-cfgr-group-size")
      options.maximum_cfgr_group_size = parse_size(value);
    else if (option == "--cfgr-candidate-cache-capacity")
      options.cfgr_candidate_cache_capacity = parse_size(value);
    else if (option == "--cfgr-conflict-guidance") {
      if (value == "off") {
        options.cfgr_conflict_guidance = CfgrConflictGuidance::Disabled;
      } else if (value == "structural") {
        options.cfgr_conflict_guidance = CfgrConflictGuidance::StructuralOnly;
      } else if (value == "validation-only") {
        options.cfgr_conflict_guidance = CfgrConflictGuidance::ValidationOnly;
      } else if (value == "validation-and-structural" || value == "validation") {
        options.cfgr_conflict_guidance =
            CfgrConflictGuidance::ValidationAndStructural;
      } else {
        throw std::invalid_argument("unknown CFGR conflict guidance");
      }
    }
    else if (option == "--max-wall-time-ms") {
      options.maximum_wall_time_ms = parse_unsigned(value);
      if (options.maximum_wall_time_ms >
          std::numeric_limits<std::uint64_t>::max() / 1'000'000) {
        throw std::out_of_range("wall time");
      }
    }
    else if (option == "--max-end-to-end-time-ms") {
      options.maximum_end_to_end_time_ms = parse_unsigned(value);
      if (*options.maximum_end_to_end_time_ms >
          std::numeric_limits<std::uint64_t>::max() / 1'000'000) {
        throw std::out_of_range("end-to-end time");
      }
    }
    else if (!parse_generated_option(option, value, generated))
      throw std::invalid_argument("unknown option: " + std::string(option));
  }
  if (!fixture.has_value() || !objective.has_value() || !mode.has_value()) {
    throw std::invalid_argument("fixture, objective, and one mode are required");
  }
  options.fixture = *fixture;
  options.objective = *objective;
  options.mode = *mode;
  if ((options.profile_local_search || options.incremental_objective_enabled ||
       seen.count("--max-three-function-move-combinations") != 0 ||
       seen.count("--max-four-function-move-combinations") != 0 ||
        options.deterministic_multi_start ||
        options.balanced_deterministic_multi_start ||
        options.adaptive_balanced_deterministic_multi_start ||
       !options.search_start_nodes.empty()) &&
       options.mode != Mode::LocalSearch) {
    throw std::invalid_argument("local-search options require --local-search");
  }
  if (seen.count("--max-path-exploration-steps") != 0 &&
      options.mode != Mode::Greedy) {
    throw std::invalid_argument(
        "path-exploration limit requires --greedy");
  }
  const auto cfgr_option_seen = [&] {
    return seen.count("--max-cfgr-function-groups") != 0 ||
           seen.count("--max-cfgr-assignment-candidates") != 0 ||
           seen.count("--max-cfgr-route-candidate-evaluations") != 0 ||
           seen.count("--max-cfgr-group-size") != 0 ||
           seen.count("--cfgr-conflict-guidance") != 0 ||
           seen.count("--cfgr-incremental-objective") != 0 ||
           seen.count("--cfgr-no-incremental-objective") != 0 ||
           seen.count("--cfgr-reuse-input-validation") != 0 ||
           seen.count("--cfgr-candidate-cache-capacity") != 0 ||
           seen.count("--cfgr-adaptive-partial-validation") != 0 ||
           seen.count("--cfgr-dependency-partial-validation") != 0 ||
           seen.count("--cfgr-ace") != 0 || seen.count("--cfgr-ace-adaptive") != 0 ||
           seen.count("--cfgr-ace-no-fusion") != 0 || seen.count("--cfgr-ace-cpu") != 0 ||
           seen.count("--cfgr-ace-memory") != 0 || seen.count("--cfgr-ace-affinity") != 0 ||
           seen.count("--cfgr-ace-relations") != 0 || seen.count("--cfgr-ace-deadline") != 0;
  };
  if (cfgr_option_seen() && options.mode != Mode::CfgrMulti) {
    throw std::invalid_argument("CFGR multi options require --cfgr-multi");
  }
  if ((options.cfgr_ace_adaptive || options.cfgr_ace_no_fusion || options.cfgr_ace_cpu ||
       options.cfgr_ace_memory || options.cfgr_ace_affinity || options.cfgr_ace_relations ||
       options.cfgr_ace_deadline) && !options.cfgr_ace_enabled)
    throw std::invalid_argument("ACE controls require --cfgr-ace");
  if (options.maximum_end_to_end_time_ms.has_value() &&
       options.mode != Mode::Oracle && options.mode != Mode::LocalSearch &&
       options.mode != Mode::Greedy && options.mode != Mode::CfgrMulti) {
    throw std::invalid_argument(
        "end-to-end budget requires oracle, local-search, greedy, or CFGR multi search modes");
  }
  validate_multi_start_options(options);
  if (options.fixture == "sized") {
    if (has_diversified_values(generated)) {
      throw std::invalid_argument(
          "diversified fixture options require --fixture diversified");
    }
    options.size_controlled = make_size_controlled_config(generated, *objective);
    if (options.size_controlled->partition ==
            solver_fixture::SizeControlledPartition::Holdout &&
        (options.mode == Mode::Oracle || options.mode == Mode::LocalSearch ||
         options.mode == Mode::Greedy || options.mode == Mode::CfgrMulti)) {
      throw std::invalid_argument(
          "holdout is evaluation-only; optimization is not permitted");
    }
  } else if (options.fixture == "diversified") {
    options.diversified = make_diversified_config(generated, *objective);
    if (options.diversified->partition ==
            solver_fixture::SizeControlledPartition::Holdout &&
        (options.mode == Mode::Oracle || options.mode == Mode::LocalSearch ||
         options.mode == Mode::Greedy || options.mode == Mode::CfgrMulti)) {
      throw std::invalid_argument(
          "holdout is evaluation-only; optimization is not permitted");
    }
  } else if (has_common_values(generated) ||
             has_diversified_values(generated)) {
    throw std::invalid_argument(
        "generated fixture options require --fixture sized or diversified");
  }
  return options;
}

MappingSolverInput make_input(const Options& options) {
  if (options.diversified.has_value()) {
    return solver_fixture::make_diversified_input(*options.diversified);
  }
  if (options.size_controlled.has_value()) {
    return solver_fixture::make_size_controlled_input(*options.size_controlled);
  }
  return solver_fixture::make_input(options.fixture, options.objective);
}

}
