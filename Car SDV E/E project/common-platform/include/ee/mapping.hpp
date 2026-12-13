#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee {

inline constexpr std::uint64_t cpu_capacity_scale_microcores = 1'000'000;
inline constexpr std::uint64_t maximum_model_time_ns = 3'600'000'000'000ULL;

struct ScenarioSpec {
  std::string id;
};

struct FunctionPeriod {
  std::string scenario_id;
  std::uint64_t period_ns;
};

struct FunctionCpuCost {
  std::string scenario_id;
  std::string node_id;
  std::uint64_t execution_ns_per_job;
};

struct FunctionSpec {
  std::string id;
  std::uint64_t relative_deadline_ns;
  std::uint64_t memory_bytes;
  std::vector<std::string> allowed_nodes;
  std::vector<std::string> required_interfaces;
  std::string io_zone;
  std::vector<FunctionPeriod> periods;
  std::vector<FunctionCpuCost> cpu_costs;
};

struct NodeSpec {
  std::string id;
  std::uint64_t cpu_capacity_microcores;
  std::uint64_t memory_capacity_bytes;
  std::vector<std::string> supported_interfaces;
  std::vector<std::string> supported_io_zones;
  std::string failure_domain_id;
};

struct ScenarioRate {
  std::string scenario_id;
  std::uint64_t messages_numerator;
  std::uint64_t messages_denominator;
};

struct DependencyEdge {
  std::string id;
  std::string source_function_id;
  std::string destination_function_id;
  std::uint64_t payload_bytes;
  std::vector<ScenarioRate> rates;
};

struct DirectedLink {
  std::string id;
  std::string source_node_id;
  std::string destination_node_id;
  std::uint64_t bandwidth_bytes_per_second;
};

enum class FunctionRelationKind {
  ColocateNode,
  SeparateNode,
  SeparateFailureDomain,
};

struct FunctionRelation {
  FunctionRelationKind kind;
  std::vector<std::string> function_ids;
};

struct MappingProblem {
  std::vector<ScenarioSpec> scenarios;
  std::vector<FunctionSpec> functions;
  std::vector<NodeSpec> nodes;
  std::vector<DependencyEdge> edges;
  std::vector<DirectedLink> links;
  std::vector<FunctionRelation> relations;
};

struct FunctionAssignment {
  std::string function_id;
  std::string node_id;
};

struct EdgeRoute {
  std::string edge_id;
  std::vector<std::string> link_ids;
};

struct FunctionMapping {
  std::vector<FunctionAssignment> assignments;
  std::vector<EdgeRoute> routes;
};

enum class MappingValidationStatus {
  InvalidModel,
  InvalidMapping,
  InfeasibleMapping,
  Feasible,
};

enum class MappingIssueCode {
  EmptyModel,
  InvalidScenario,
  DuplicateScenarioId,
  InvalidFunction,
  DuplicateFunctionId,
  InvalidNode,
  DuplicateNodeId,
  InvalidEdge,
  DuplicateEdgeId,
  InvalidLink,
  DuplicateLinkId,
  InvalidRelation,
  MissingScenarioPeriod,
  DuplicateScenarioPeriod,
  MissingCpuCost,
  DuplicateCpuCost,
  MissingScenarioRate,
  DuplicateScenarioRate,
  ArithmeticOverflow,
  MissingAssignment,
  DuplicateAssignment,
  UnknownAssignedFunction,
  UnknownAssignedNode,
  MissingRoute,
  UnexpectedRoute,
  DuplicateRoute,
  UnknownRouteEdge,
  UnknownRouteLink,
  RouteDiscontinuity,
  RouteEndpointMismatch,
  NodeAffinityViolation,
  InterfaceAffinityViolation,
  IoZoneAffinityViolation,
  ExecutionCostExceedsDeadline,
  CpuCapacityExceeded,
  MemoryCapacityExceeded,
  ColocationViolation,
  SeparationViolation,
  FailureDomainViolation,
  LinkBandwidthExceeded,
};

struct MappingIssue {
  MappingIssueCode code;
  std::string subject_id;
  std::optional<std::string> scenario_id;
  std::uint64_t observed_value{};
  std::uint64_t limit_value{};
};

struct MappingValidationReport {
  MappingValidationStatus status{MappingValidationStatus::InvalidModel};
  std::vector<MappingIssue> issues;

  [[nodiscard]] bool feasible() const noexcept {
    return status == MappingValidationStatus::Feasible;
  }
};

[[nodiscard]] MappingValidationReport validate_mapping(
    const MappingProblem& problem, const FunctionMapping& mapping);

}
