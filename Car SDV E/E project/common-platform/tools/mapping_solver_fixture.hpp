#pragma once

#include "ee/mapping_solver.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace zonalsdv::ee::solver_fixture {

[[nodiscard]] MappingSolverInput make_input(
    std::string_view fixture_name, SolverObjectiveKind objective);

enum class SizeControlledPartition {
  Train,
  Validation,
  Holdout,
};

struct SizeControlledObjectiveConfig {
  std::uint64_t scenario_weight;
  std::uint64_t cpu_weight;
  std::uint64_t traffic_weight;
  std::uint64_t cpu_scale_ppm;
  std::uint64_t traffic_scale_bytes_per_second;
};

struct SizeControlledFixtureConfig {
  std::size_t function_count;
  SizeControlledPartition partition;
  std::uint64_t seed;
  SolverObjectiveKind objective;
  SizeControlledObjectiveConfig objective_config;
};

struct DiversifiedFixtureConfig {
  std::size_t function_count;
  std::size_t node_count;
  std::size_t options_per_function;
  std::size_t scenario_count;
  std::size_t maximum_fan_out;
  std::size_t colocate_pair_count;
  std::size_t separate_node_pair_count;
  std::size_t separate_domain_pair_count;
  std::uint64_t node_cpu_capacity_microcores;
  std::uint64_t node_memory_capacity_bytes;
  std::uint64_t link_capacity_bytes_per_second;
  SizeControlledPartition partition;
  std::uint64_t seed;
  SolverObjectiveKind objective;
  SizeControlledObjectiveConfig objective_config;
};

[[nodiscard]] const char* partition_name(
    SizeControlledPartition partition) noexcept;

[[nodiscard]] MappingSolverInput make_size_controlled_input(
    const SizeControlledFixtureConfig& config);

[[nodiscard]] MappingSolverInput make_diversified_input(
    const DiversifiedFixtureConfig& config);

}
