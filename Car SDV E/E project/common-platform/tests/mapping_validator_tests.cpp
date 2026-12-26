#include "ee/mapping.hpp"

#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using zonalsdv::ee::DependencyEdge;
using zonalsdv::ee::DirectedLink;
using zonalsdv::ee::EdgeRoute;
using zonalsdv::ee::FunctionAssignment;
using zonalsdv::ee::FunctionCpuCost;
using zonalsdv::ee::FunctionMapping;
using zonalsdv::ee::FunctionPeriod;
using zonalsdv::ee::FunctionRelation;
using zonalsdv::ee::FunctionRelationKind;
using zonalsdv::ee::FunctionSpec;
using zonalsdv::ee::MappingIssueCode;
using zonalsdv::ee::MappingProblem;
using zonalsdv::ee::MappingValidationStatus;
using zonalsdv::ee::NodeSpec;
using zonalsdv::ee::ScenarioRate;
using zonalsdv::ee::ScenarioSpec;
using zonalsdv::ee::validate_mapping;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool has_issue(const zonalsdv::ee::MappingValidationReport& report,
               const MappingIssueCode code) {
  for (const auto& issue : report.issues) {
    if (issue.code == code) return true;
  }
  return false;
}

MappingProblem make_problem() {
  MappingProblem problem;
  problem.scenarios = {{"steady"}, {"burst"}};
  problem.nodes = {
      {"zone-a", 800'000, 128, {"can-fd"}, {"front"}, "fault-a"},
      {"zone-b", 800'000, 128, {"ethernet"}, {"rear"}, "fault-b"},
  };
  problem.functions = {
      {"brake-control", 400'000, 32, {"zone-a"}, {"can-fd"}, "front",
       {{"steady", 1'000'000}, {"burst", 500'000}},
       {{"steady", "zone-a", 100'000}, {"burst", "zone-a", 200'000}}},
      {"camera", 400'000, 48, {"zone-b"}, {"ethernet"}, "rear",
       {{"steady", 1'000'000}, {"burst", 500'000}},
       {{"steady", "zone-b", 100'000}, {"burst", "zone-b", 200'000}}},
  };
  problem.edges = {
      {"brake-to-camera", "brake-control", "camera", 16,
       {{"steady", 100, 1}, {"burst", 500, 1}}},
  };
  problem.links = {{"link-a-b", "zone-a", "zone-b", 20'000}};
  return problem;
}

FunctionMapping make_mapping() {
  return {{{"brake-control", "zone-a"}, {"camera", "zone-b"}},
          {{"brake-to-camera", {"link-a-b"}}}};
}

void test_valid_manual_mapping_when_all_scenarios_fit() {
  const auto report = validate_mapping(make_problem(), make_mapping());
  check(report.status == MappingValidationStatus::Feasible && report.feasible(),
        "feasible manual mapping is accepted across scenarios");
}

void test_mapping_is_invalid_when_assignment_is_missing() {
  auto mapping = make_mapping();
  mapping.assignments.pop_back();
  const auto report = validate_mapping(make_problem(), mapping);
  check(report.status == MappingValidationStatus::InvalidMapping &&
            has_issue(report, MappingIssueCode::MissingAssignment),
        "missing function assignment is classified as invalid mapping");
}

void test_mapping_is_invalid_when_function_is_assigned_twice() {
  auto mapping = make_mapping();
  mapping.assignments.push_back(mapping.assignments.front());
  const auto report = validate_mapping(make_problem(), mapping);
  check(report.status == MappingValidationStatus::InvalidMapping &&
            has_issue(report, MappingIssueCode::DuplicateAssignment),
        "duplicate function assignment is classified as invalid mapping");
}

void test_mapping_is_infeasible_when_node_affinity_fails() {
  auto mapping = make_mapping();
  mapping.assignments.front().node_id = "zone-b";
  mapping.routes.front().link_ids.clear();
  const auto report = validate_mapping(make_problem(), mapping);
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::NodeAffinityViolation),
        "assignment outside allowed nodes is infeasible");
}

void test_mapping_is_infeasible_when_scenario_cpu_exceeds_capacity() {
  auto problem = make_problem();
  problem.functions.front().cpu_costs[1].execution_ns_per_job = 450'000;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::CpuCapacityExceeded),
        "scenario CPU utilization above node capacity is infeasible");
}

void test_mapping_is_infeasible_when_execution_cost_exceeds_deadline() {
  auto problem = make_problem();
  problem.nodes.front().cpu_capacity_microcores = 2'000'000;
  problem.functions.front().cpu_costs[1].execution_ns_per_job = 450'000;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::ExecutionCostExceedsDeadline),
        "single-job execution cost above the relative deadline is infeasible");
}

void test_mapping_is_infeasible_when_memory_exceeds_capacity() {
  auto problem = make_problem();
  problem.functions.front().memory_bytes = 129;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::MemoryCapacityExceeded),
        "node memory demand above capacity is infeasible");
}

void test_mapping_is_infeasible_when_dependency_route_breaks() {
  auto mapping = make_mapping();
  mapping.routes.front().link_ids = {"link-a-b", "link-a-b"};
  const auto report = validate_mapping(make_problem(), mapping);
  check(report.status == MappingValidationStatus::InvalidMapping &&
            has_issue(report, MappingIssueCode::RouteDiscontinuity),
        "non-contiguous dependency route is invalid mapping");
}

void test_mapping_is_infeasible_when_link_bandwidth_is_exceeded() {
  auto problem = make_problem();
  problem.links.front().bandwidth_bytes_per_second = 100;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::LinkBandwidthExceeded),
        "scenario traffic above route bandwidth is infeasible");
}

void test_mapping_is_invalid_when_model_rate_arithmetic_overflows() {
  auto problem = make_problem();
  problem.edges.front().payload_bytes = std::numeric_limits<std::uint64_t>::max();
  problem.edges.front().rates.front().messages_numerator = 2;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InvalidModel &&
            has_issue(report, MappingIssueCode::ArithmeticOverflow),
        "unrepresentable traffic demand is invalid model rather than infeasible");
}

void test_mapping_is_invalid_when_scenario_rate_denominator_is_zero() {
  auto problem = make_problem();
  problem.edges.front().rates.front().messages_denominator = 0;
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InvalidModel &&
            has_issue(report, MappingIssueCode::InvalidEdge),
        "zero message-rate denominator is invalid model data");
}

void test_mapping_is_invalid_when_scenario_period_is_missing() {
  auto problem = make_problem();
  problem.functions.front().periods.pop_back();
  const auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InvalidModel &&
            has_issue(report, MappingIssueCode::MissingScenarioPeriod),
        "missing scenario period is invalid model data");
}

void test_relation_and_io_affinity_constraints() {
  auto problem = make_problem();
  problem.relations.push_back(
      {FunctionRelationKind::SeparateFailureDomain,
       {"brake-control", "camera"}});
  problem.nodes[1].failure_domain_id = problem.nodes[0].failure_domain_id;
  auto report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::FailureDomainViolation),
        "same failure domain violates modeled separation relation");

  problem = make_problem();
  problem.relations.push_back(
      {FunctionRelationKind::ColocateNode,
       {"brake-control", "camera"}});
  report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::ColocationViolation),
        "functions in a colocation group share one node");

  problem = make_problem();
  problem.functions.front().allowed_nodes = {"zone-a", "zone-b"};
  problem.functions.front().required_interfaces.clear();
  problem.functions.front().io_zone.clear();
  problem.functions.front().cpu_costs.push_back({"steady", "zone-b", 100'000});
  problem.functions.front().cpu_costs.push_back({"burst", "zone-b", 200'000});
  problem.relations.push_back(
      {FunctionRelationKind::SeparateNode,
       {"brake-control", "camera"}});
  auto mapping = make_mapping();
  mapping.assignments.front().node_id = "zone-b";
  mapping.routes.front().link_ids.clear();
  report = validate_mapping(problem, mapping);
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::SeparationViolation),
        "functions in a node-separation group map to distinct nodes");

  problem = make_problem();
  problem.functions.front().required_interfaces = {"ethernet"};
  report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::InterfaceAffinityViolation),
        "unsupported required interface violates node affinity");

  problem = make_problem();
  problem.functions.front().io_zone = "rear";
  report = validate_mapping(problem, make_mapping());
  check(report.status == MappingValidationStatus::InfeasibleMapping &&
            has_issue(report, MappingIssueCode::IoZoneAffinityViolation),
        "function I/O zone must be supported by its assigned node");
}

}

int main() {
  test_valid_manual_mapping_when_all_scenarios_fit();
  test_mapping_is_invalid_when_assignment_is_missing();
  test_mapping_is_invalid_when_function_is_assigned_twice();
  test_mapping_is_infeasible_when_node_affinity_fails();
  test_mapping_is_infeasible_when_scenario_cpu_exceeds_capacity();
  test_mapping_is_infeasible_when_execution_cost_exceeds_deadline();
  test_mapping_is_infeasible_when_memory_exceeds_capacity();
  test_mapping_is_infeasible_when_dependency_route_breaks();
  test_mapping_is_infeasible_when_link_bandwidth_is_exceeded();
  test_mapping_is_invalid_when_model_rate_arithmetic_overflows();
  test_mapping_is_invalid_when_scenario_rate_denominator_is_zero();
  test_mapping_is_invalid_when_scenario_period_is_missing();
  test_relation_and_io_affinity_constraints();
  return failures == 0 ? 0 : 1;
}
