#pragma once

#include "mapping_solver_fixture.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

namespace zonalsdv::ee::solver_bridge {

struct GeneratedFixtureValues {
  std::optional<std::size_t> function_count;
  std::optional<solver_fixture::SizeControlledPartition> partition;
  std::optional<std::uint64_t> seed;
  std::optional<std::uint64_t> scenario_weight;
  std::optional<std::uint64_t> cpu_weight;
  std::optional<std::uint64_t> traffic_weight;
  std::optional<std::uint64_t> cpu_scale;
  std::optional<std::uint64_t> traffic_scale;
  std::optional<std::size_t> node_count;
  std::optional<std::size_t> options_per_function;
  std::optional<std::size_t> scenario_count;
  std::optional<std::size_t> maximum_fan_out;
  std::optional<std::size_t> colocate_pair_count;
  std::optional<std::size_t> separate_node_pair_count;
  std::optional<std::size_t> separate_domain_pair_count;
  std::optional<std::uint64_t> node_cpu_capacity;
  std::optional<std::uint64_t> node_memory_capacity;
  std::optional<std::uint64_t> link_capacity;
};

[[nodiscard]] bool parse_generated_option(
    std::string_view option, const std::string& value,
    GeneratedFixtureValues& values);

[[nodiscard]] bool has_common_values(const GeneratedFixtureValues& values);
[[nodiscard]] bool has_diversified_values(
    const GeneratedFixtureValues& values);

[[nodiscard]] solver_fixture::SizeControlledFixtureConfig
make_size_controlled_config(const GeneratedFixtureValues& values,
                            SolverObjectiveKind objective);

[[nodiscard]] solver_fixture::DiversifiedFixtureConfig
make_diversified_config(const GeneratedFixtureValues& values,
                        SolverObjectiveKind objective);

void write_diversified_context(
    const solver_fixture::DiversifiedFixtureConfig& config,
    const MappingSolverInput& input, std::ostream& output);

}
