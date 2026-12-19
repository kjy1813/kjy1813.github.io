#include "mapping_solver_bridge_options.hpp"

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

struct GeneratedValues {
  std::optional<std::size_t> function_count;
  std::optional<solver_fixture::SizeControlledPartition> partition;
  std::optional<std::uint64_t> seed;
  std::optional<std::uint64_t> scenario_weight;
  std::optional<std::uint64_t> cpu_weight;
  std::optional<std::uint64_t> traffic_weight;
  std::optional<std::uint64_t> cpu_scale;
  std::optional<std::uint64_t> traffic_scale;
};

std::uint64_t parse_unsigned(const std::string& text) {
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

solver_fixture::SizeControlledPartition parse_partition(
    const std::string_view value) {
  if (value == "train") return solver_fixture::SizeControlledPartition::Train;
  if (value == "validation") {
    return solver_fixture::SizeControlledPartition::Validation;
  }
  if (value == "holdout") {
    return solver_fixture::SizeControlledPartition::Holdout;
  }
  throw std::invalid_argument("unknown partition");
}

void set_mode(std::optional<Mode>& destination, const Mode mode) {
  if (destination.has_value()) {
    throw std::invalid_argument("exactly one mode is required");
  }
  destination = mode;
}

bool complete(const GeneratedValues& values) {
  return values.function_count.has_value() && values.partition.has_value() &&
         values.seed.has_value() && values.scenario_weight.has_value() &&
         values.cpu_weight.has_value() && values.traffic_weight.has_value() &&
         values.cpu_scale.has_value() && values.traffic_scale.has_value();
}

bool any(const GeneratedValues& values) {
  return values.function_count.has_value() || values.partition.has_value() ||
         values.seed.has_value() || values.scenario_weight.has_value() ||
         values.cpu_weight.has_value() || values.traffic_weight.has_value() ||
         values.cpu_scale.has_value() || values.traffic_scale.has_value();
}

solver_fixture::SizeControlledFixtureConfig generated_config(
    const GeneratedValues& values, const SolverObjectiveKind objective) {
  if (!complete(values)) {
    throw std::invalid_argument(
        "sized fixture requires functions, partition, seed, weights, and scales");
  }
  return {*values.function_count,
          *values.partition,
          *values.seed,
          objective,
          {*values.scenario_weight, *values.cpu_weight, *values.traffic_weight,
           *values.cpu_scale, *values.traffic_scale}};
}

}

void usage(std::ostream& output) {
  output << "Usage: mapping_solver_bridge --fixture "
             "tradeoff|constraints|infeasible|sized --objective nominal|robust "
             "(--emit-model | --oracle | --local-search | --validate-candidate "
             "[--assignment-node INDEX ...] [--route-candidate INDEX ...]) "
             "[--max-assignments N] [--max-routes N] "
             "[--max-candidate-evaluations N] "
             "[--max-local-search-iterations N] [--max-wall-time-ms N]\n"
            "Sized fixture options: --functions 4|8|16|32|64 "
            "--partition train|validation|holdout --seed N --scenario-weight N "
            "--cpu-weight N --traffic-weight N --cpu-scale-ppm N "
            "--traffic-scale-bytes-per-second N\n";
}

Options parse_options(const int argc, char** argv) {
  std::optional<std::string> fixture;
  std::optional<SolverObjectiveKind> objective;
  std::optional<Mode> mode;
  GeneratedValues generated;
  Options options;
  std::set<std::string> seen;
  for (int index = 1; index < argc; ++index) {
    const std::string_view option{argv[index]};
    if (option == "--help") {
      usage(std::cout);
      throw std::invalid_argument("");
    }
    if (option == "--emit-model" || option == "--validate-candidate" ||
        option == "--oracle" || option == "--local-search") {
      set_mode(mode, option == "--emit-model"       ? Mode::EmitModel
                     : option == "--validate-candidate"
                         ? Mode::ValidateCandidate
                     : option == "--oracle" ? Mode::Oracle
                                              : Mode::LocalSearch);
      continue;
    }
    if (option != "--assignment-node" && option != "--route-candidate" &&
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
    else if (option == "--max-assignments")
      options.maximum_assignments = parse_unsigned(value);
    else if (option == "--max-routes")
      options.maximum_routes = parse_unsigned(value);
    else if (option == "--max-candidate-evaluations")
      options.maximum_candidate_evaluations = parse_unsigned(value);
    else if (option == "--max-local-search-iterations")
      options.maximum_local_search_iterations = parse_unsigned(value);
    else if (option == "--max-wall-time-ms") {
      options.maximum_wall_time_ms = parse_unsigned(value);
      if (options.maximum_wall_time_ms >
          std::numeric_limits<std::uint64_t>::max() / 1'000'000) {
        throw std::out_of_range("wall time");
      }
    }
    else if (option == "--functions")
      generated.function_count = parse_size(value);
    else if (option == "--partition")
      generated.partition = parse_partition(value);
    else if (option == "--seed")
      generated.seed = parse_unsigned(value);
    else if (option == "--scenario-weight")
      generated.scenario_weight = parse_unsigned(value);
    else if (option == "--cpu-weight")
      generated.cpu_weight = parse_unsigned(value);
    else if (option == "--traffic-weight")
      generated.traffic_weight = parse_unsigned(value);
    else if (option == "--cpu-scale-ppm")
      generated.cpu_scale = parse_unsigned(value);
    else if (option == "--traffic-scale-bytes-per-second")
      generated.traffic_scale = parse_unsigned(value);
    else
      throw std::invalid_argument("unknown option: " + std::string(option));
  }
  if (!fixture.has_value() || !objective.has_value() || !mode.has_value()) {
    throw std::invalid_argument("fixture, objective, and one mode are required");
  }
  options.fixture = *fixture;
  options.objective = *objective;
  options.mode = *mode;
  if (options.fixture == "sized") {
    options.size_controlled = generated_config(generated, *objective);
    if (options.size_controlled->partition ==
            solver_fixture::SizeControlledPartition::Holdout &&
        (options.mode == Mode::Oracle || options.mode == Mode::LocalSearch)) {
      throw std::invalid_argument(
          "holdout is evaluation-only; optimization is not permitted");
    }
  } else if (any(generated)) {
    throw std::invalid_argument("sized fixture options require --fixture sized");
  }
  return options;
}

MappingSolverInput make_input(const Options& options) {
  if (options.size_controlled.has_value()) {
    return solver_fixture::make_size_controlled_input(*options.size_controlled);
  }
  return solver_fixture::make_input(options.fixture, options.objective);
}

void write_fixture_context(const Options& options,
                           const MappingSolverInput& input,
                           std::ostream& output) {
  if (!options.size_controlled.has_value()) return;
  const auto& config = *options.size_controlled;
  std::size_t route_count = 0;
  for (const auto& routes : input.route_candidates) {
    route_count += routes.candidates.size();
  }
  output << ",\"fixture_config\":{\"name\":\"sized-v1\""
         << ",\"function_count\":" << config.function_count
         << ",\"node_count\":" << input.problem.nodes.size()
         << ",\"edge_count\":" << input.problem.edges.size()
         << ",\"link_count\":" << input.problem.links.size()
         << ",\"route_candidate_count\":" << route_count
         << ",\"partition\":\""
          << solver_fixture::partition_name(config.partition)
          << "\",\"seed\":" << config.seed
          << ",\"rng_algorithm\":\"std::mt19937_64\""
          << ",\"rng_adapter\":\"bounded-range-v1\""
          << '}';
}

}
