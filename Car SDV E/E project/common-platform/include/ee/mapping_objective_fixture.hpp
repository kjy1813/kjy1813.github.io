#pragma once

#include "ee/mapping.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee::objective_fixture {

enum class ObjectiveKind {
  NominalMeanPeak,
  RobustWorstPeak,
};

struct ObjectiveMetrics {
  std::vector<std::uint64_t> scenario_peak_cpu_ppm;
  std::uint64_t nominal_peak_sum_ppm{};
  std::uint64_t worst_scenario_peak_ppm{};
};

struct ObjectiveEvaluation {
  MappingValidationReport validation;
  std::optional<ObjectiveMetrics> metrics;
};

enum class EnumerationStatus {
  Optimal,
  InvalidFixture,
  NoFeasibleMapping,
};

struct EnumerationResult {
  EnumerationStatus status{EnumerationStatus::InvalidFixture};
  ObjectiveKind objective{ObjectiveKind::NominalMeanPeak};
  std::optional<FunctionMapping> mapping;
  std::optional<ObjectiveMetrics> metrics;
  std::uint64_t assignments_evaluated{};
  std::uint64_t feasible_assignments{};
};

[[nodiscard]] MappingProblem make_problem();

[[nodiscard]] FunctionMapping make_mapping(const std::string& x_node_id);

[[nodiscard]] ObjectiveEvaluation evaluate_mapping(
    const FunctionMapping& mapping);

[[nodiscard]] bool objective_less(ObjectiveKind objective,
                                  const ObjectiveMetrics& left,
                                  const ObjectiveMetrics& right) noexcept;

[[nodiscard]] EnumerationResult enumerate(ObjectiveKind objective);

}
