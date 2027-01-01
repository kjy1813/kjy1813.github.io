#include "mapping_solver_bridge_generated.hpp"

#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>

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

bool complete_common(const GeneratedFixtureValues& values) {
  return values.function_count.has_value() && values.partition.has_value() &&
         values.seed.has_value() && values.scenario_weight.has_value() &&
         values.cpu_weight.has_value() && values.traffic_weight.has_value() &&
         values.cpu_scale.has_value() && values.traffic_scale.has_value();
}

bool complete_diversified(const GeneratedFixtureValues& values) {
  return values.node_count.has_value() &&
         values.options_per_function.has_value() &&
         values.scenario_count.has_value() &&
         values.maximum_fan_out.has_value() &&
         values.colocate_pair_count.has_value() &&
         values.separate_node_pair_count.has_value() &&
         values.separate_domain_pair_count.has_value() &&
         values.node_cpu_capacity.has_value() &&
         values.node_memory_capacity.has_value() &&
         values.link_capacity.has_value();
}

solver_fixture::SizeControlledObjectiveConfig objective_config(
    const GeneratedFixtureValues& values) {
  return {*values.scenario_weight, *values.cpu_weight, *values.traffic_weight,
          *values.cpu_scale, *values.traffic_scale};
}

}

bool parse_generated_option(const std::string_view option,
                            const std::string& value,
                            GeneratedFixtureValues& values) {
  if (option == "--functions") values.function_count = parse_size(value);
  else if (option == "--partition") values.partition = parse_partition(value);
  else if (option == "--seed") values.seed = parse_unsigned(value);
  else if (option == "--scenario-weight")
    values.scenario_weight = parse_unsigned(value);
  else if (option == "--cpu-weight")
    values.cpu_weight = parse_unsigned(value);
  else if (option == "--traffic-weight")
    values.traffic_weight = parse_unsigned(value);
  else if (option == "--cpu-scale-ppm")
    values.cpu_scale = parse_unsigned(value);
  else if (option == "--traffic-scale-bytes-per-second")
    values.traffic_scale = parse_unsigned(value);
  else if (option == "--ecus") values.node_count = parse_size(value);
  else if (option == "--options-per-function")
    values.options_per_function = parse_size(value);
  else if (option == "--scenario-count")
    values.scenario_count = parse_size(value);
  else if (option == "--max-fan-out")
    values.maximum_fan_out = parse_size(value);
  else if (option == "--colocate-pairs")
    values.colocate_pair_count = parse_size(value);
  else if (option == "--separate-node-pairs")
    values.separate_node_pair_count = parse_size(value);
  else if (option == "--separate-domain-pairs")
    values.separate_domain_pair_count = parse_size(value);
  else if (option == "--node-cpu-capacity-microcores")
    values.node_cpu_capacity = parse_unsigned(value);
  else if (option == "--node-memory-capacity-bytes")
    values.node_memory_capacity = parse_unsigned(value);
  else if (option == "--link-capacity-bytes-per-second")
    values.link_capacity = parse_unsigned(value);
  else
    return false;
  return true;
}

bool has_common_values(const GeneratedFixtureValues& values) {
  return values.function_count.has_value() || values.partition.has_value() ||
         values.seed.has_value() || values.scenario_weight.has_value() ||
         values.cpu_weight.has_value() || values.traffic_weight.has_value() ||
         values.cpu_scale.has_value() || values.traffic_scale.has_value();
}

bool has_diversified_values(const GeneratedFixtureValues& values) {
  return values.node_count.has_value() ||
         values.options_per_function.has_value() ||
         values.scenario_count.has_value() ||
         values.maximum_fan_out.has_value() ||
         values.colocate_pair_count.has_value() ||
         values.separate_node_pair_count.has_value() ||
         values.separate_domain_pair_count.has_value() ||
         values.node_cpu_capacity.has_value() ||
         values.node_memory_capacity.has_value() ||
         values.link_capacity.has_value();
}

solver_fixture::SizeControlledFixtureConfig make_size_controlled_config(
    const GeneratedFixtureValues& values,
    const SolverObjectiveKind objective) {
  if (!complete_common(values)) {
    throw std::invalid_argument(
        "sized fixture requires functions, partition, seed, weights, and scales");
  }
  return {*values.function_count, *values.partition, *values.seed, objective,
          objective_config(values)};
}

solver_fixture::DiversifiedFixtureConfig make_diversified_config(
    const GeneratedFixtureValues& values,
    const SolverObjectiveKind objective) {
  if (!complete_common(values) || !complete_diversified(values)) {
    throw std::invalid_argument(
        "diversified fixture requires all topology, capacity, partition, seed, "
        "weight, and scale controls");
  }
  return {*values.function_count,
          *values.node_count,
          *values.options_per_function,
          *values.scenario_count,
          *values.maximum_fan_out,
          *values.colocate_pair_count,
          *values.separate_node_pair_count,
          *values.separate_domain_pair_count,
          *values.node_cpu_capacity,
          *values.node_memory_capacity,
          *values.link_capacity,
          *values.partition,
          *values.seed,
          objective,
          objective_config(values)};
}

void write_diversified_context(
    const solver_fixture::DiversifiedFixtureConfig& config,
    const MappingSolverInput& input, std::ostream& output) {
  std::size_t route_count = 0;
  for (const auto& routes : input.route_candidates) {
    route_count += routes.candidates.size();
  }
  output << ",\"fixture_config\":{\"name\":\"diversified-v1\""
         << ",\"function_count\":" << config.function_count
         << ",\"node_count\":" << config.node_count
         << ",\"options_per_function\":" << config.options_per_function
         << ",\"scenario_count\":" << config.scenario_count
         << ",\"maximum_fan_out\":" << config.maximum_fan_out
         << ",\"colocate_pair_count\":" << config.colocate_pair_count
         << ",\"separate_node_pair_count\":"
         << config.separate_node_pair_count
         << ",\"separate_domain_pair_count\":"
         << config.separate_domain_pair_count
         << ",\"node_cpu_capacity_microcores\":"
         << config.node_cpu_capacity_microcores
         << ",\"node_memory_capacity_bytes\":"
         << config.node_memory_capacity_bytes
         << ",\"link_capacity_bytes_per_second\":"
         << config.link_capacity_bytes_per_second
         << ",\"edge_count\":" << input.problem.edges.size()
         << ",\"link_count\":" << input.problem.links.size()
         << ",\"route_candidate_count\":" << route_count
         << ",\"partition\":\""
         << solver_fixture::partition_name(config.partition)
         << "\",\"seed\":" << config.seed
         << ",\"rng_algorithm\":\"std::mt19937_64\""
         << ",\"rng_adapter\":\"bounded-range-v1-partition-domain-v1\""
         << ",\"scenario_generation\":\""
         << (config.scenario_count == 1 ? "single-scenario-v1"
                                        : "pairwise-competing-v1")
         << "\""
         << ",\"placement_choice\":\""
         << (config.options_per_function == 1
                 ? "fixed-single-option-v1"
                 : "multiple-options-v1")
         << "\""
         << ",\"comparison_eligibility\":\""
         << (config.scenario_count == 1
                 ? "excluded-single-scenario-v1"
                 : config.options_per_function == 1
                       ? "excluded-fixed-placement-v1"
                       : "eligible-diversified-v1")
         << "\""
         << ",\"failure_domain_generation\":\"two-domain-round-robin-v1\""
         << ",\"topology_family\":\"forward-banded-dag-v1\""
         << ",\"relation_generation\":"
            "\"disjoint-adjacent-function-pairs-v1\""
         << ",\"route_scope\":\"placement-only\""
         << ",\"route_generation\":"
            "\"direct-endpoint-candidates-v1\"}";
}

}
