#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace zonalsdv::ee::dev03 {

inline constexpr unsigned constraint_ir_version = 1;
enum class Plan { Incremental, FullFallback };
enum class NonlinkPlan { Disabled, Incremental, FullFallback };
enum class NonlinkFallbackReason { None, InvalidModel, RouteBounds, NonlinkBounds, CandidateShape, NoState, Policy };
struct NonlinkOptions {
  bool cpu{};
  bool memory{};
  bool affinity{};
  bool relations{};
  bool deadline{};
  bool enabled() const noexcept { return cpu || memory || affinity || relations || deadline; }
};
struct NonlinkWork {
  std::uint64_t changed_functions{};
  std::uint64_t cpu_functions{};
  std::uint64_t memory_functions{};
  std::uint64_t affinity_functions{};
  std::uint64_t relation_groups{};
  std::uint64_t deadline_functions{};
};
struct Options { bool incremental{true}; bool adaptive{false}; };
struct Result {
  MappingValidationReport report;
  Plan plan;
  NonlinkPlan nonlink{NonlinkPlan::Disabled};
  NonlinkWork nonlink_work{};
  NonlinkFallbackReason nonlink_fallback_reason{NonlinkFallbackReason::None};
};

class Engine {
 public:
  Engine(MappingProblem problem, FunctionMapping initial, Options options);
  Result evaluate(FunctionMapping candidate);
  bool commit();
  void rollback();
  const MappingValidationReport& report() const noexcept { return report_; }
  const FunctionMapping& mapping() const noexcept { return mapping_; }

 private:
  using Loads = std::vector<std::vector<std::uint64_t>>;
  struct State { std::vector<std::size_t> nodes; Loads loads; };
  struct Pending { FunctionMapping mapping; MappingValidationReport report; std::optional<State> state; };
  bool compile();
  std::optional<State> make_state(const FunctionMapping& mapping, bool calculate_loads) const;
  MappingValidationReport render(const Loads& loads) const;

  MappingProblem problem_;
  FunctionMapping mapping_;
  Options options_;
  MappingValidationReport report_;
  bool supported_{false};
  std::vector<std::vector<std::vector<std::uint64_t>>> cpu_;
  std::optional<State> state_;
  std::optional<Pending> pending_;
};
}
