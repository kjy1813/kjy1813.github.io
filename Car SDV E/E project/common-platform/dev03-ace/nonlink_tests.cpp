#include "route_ace.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::dev03;
void check_nonlink(bool condition, const char* message) {
  if (!condition) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
bool equal_nonlink(const MappingValidationReport& a, const MappingValidationReport& b) {
  if (a.status != b.status || a.issues.size() != b.issues.size()) return false;
  for (std::size_t index = 0; index < a.issues.size(); ++index) {
    const auto& x = a.issues[index]; const auto& y = b.issues[index];
    if (x.code != y.code || x.subject_id != y.subject_id || x.scenario_id != y.scenario_id ||
        x.observed_value != y.observed_value || x.limit_value != y.limit_value) return false;
  }
  return true;
}
MappingProblem nonlink_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"s0"}, {"s1"}};
  problem.nodes = {{"n0", 400000, 5, {"x"}, {"front"}, "a"},
                   {"n1", 700000, 7, {"y"}, {}, "a"},
                   {"n2", 1000000, 8, {"x", "y"}, {"front"}, ""}};
  for (std::size_t index = 0; index < 4; ++index) {
    problem.functions.push_back({"f" + std::to_string(index), 5, index + 1,
      {"n0", "n1"}, {"x", "y"}, "front", {{"s0", 10}, {"s1", 10}},
      {{"s0", "n0", 2 + index}, {"s0", "n1", 6},
       {"s1", "n0", 7}, {"s1", "n1", 1 + index}}});
  }
  problem.relations = {{FunctionRelationKind::ColocateNode, {"f0", "f1", "f2"}},
                       {FunctionRelationKind::SeparateNode, {"f0", "f1", "f3"}},
                       {FunctionRelationKind::SeparateFailureDomain, {"f0", "f2", "f3"}},
                       {FunctionRelationKind::SeparateNode, {"f1", "f2"}}};
  return problem;
}
FunctionMapping nonlink_mapping(unsigned value) {
  FunctionMapping mapping;
  for (std::size_t index = 0; index < 4; ++index) {
    mapping.assignments.push_back({"f" + std::to_string(index), "n" + std::to_string(value % 3)});
    value /= 3;
  }
  return mapping;
}
int main() {
  const auto problem = nonlink_fixture();
  for (unsigned flags = 1; flags < 32; ++flags) {
    RouteOptions options;
    options.nonlink = {bool(flags & 1), bool(flags & 2), bool(flags & 4), bool(flags & 8), bool(flags & 16)};
    RouteEngine engine(problem, nonlink_mapping(0), options);
    const auto single = engine.evaluate(nonlink_mapping(1));
    check_nonlink(single.nonlink_work.changed_functions == 1 &&
        single.nonlink_work.cpu_functions == (options.nonlink.cpu ? 1U : 4U) &&
        single.nonlink_work.memory_functions == (options.nonlink.memory ? 1U : 4U) &&
        single.nonlink_work.affinity_functions == (options.nonlink.affinity ? 1U : 4U) &&
        single.nonlink_work.deadline_functions == (options.nonlink.deadline ? 1U : 4U) &&
        single.nonlink_work.relation_groups == (options.nonlink.relations ? 3U : 4U),
        "independent ablation work counters");
    engine.rollback();
    std::mt19937 generator(1701 + flags);
    for (unsigned trial = 0; trial < 400; ++trial) {
      const auto mapping = nonlink_mapping(generator() % 81);
      const auto result = engine.evaluate(mapping);
      check_nonlink(result.nonlink == NonlinkPlan::Incremental, "nonlink selected");
      check_nonlink(equal_nonlink(result.report, validate_mapping(problem, mapping)), "ordered differential");
      if (trial % 3 == 0) check_nonlink(engine.commit(), "commit");
      else engine.rollback();
    }
  }
  {
    RouteOptions all; all.nonlink = {true, true, true, true, true};
    RouteEngine engine(problem, nonlink_mapping(0), all);
    for (unsigned base = 0; base < 81; ++base) {
      engine.evaluate(nonlink_mapping(base));
      check_nonlink(engine.commit(), "exhaustive base commit");
      for (unsigned target = 0; target < 81; ++target) {
        const auto mapping = nonlink_mapping(target);
        const auto result = engine.evaluate(mapping);
        check_nonlink(result.nonlink == NonlinkPlan::Incremental &&
                      equal_nonlink(result.report, validate_mapping(problem, mapping)), "exhaustive ordered report");
        engine.rollback();
      }
    }
  }
  for (unsigned seed = 0; seed < 12; ++seed) {
    auto random_problem = problem;
    std::mt19937 generator(seed + 7123);
    for (auto& node : random_problem.nodes) {
      node.cpu_capacity_microcores = generator() % 2000001;
      node.memory_capacity_bytes = generator() % 20;
    }
    for (auto& function : random_problem.functions) {
      function.memory_bytes = generator() % 10;
      function.relative_deadline_ns = 1 + generator() % 10;
      for (auto& cost : function.cpu_costs) cost.execution_ns_per_job = generator() % 12;
    }
    RouteOptions options; options.nonlink = {true, true, true, true, true};
    RouteEngine engine(random_problem, nonlink_mapping(0), options);
    for (unsigned trial = 0; trial < 100; ++trial) {
      const auto mapping = nonlink_mapping(generator() % 81);
      const auto result = engine.evaluate(mapping);
      check_nonlink(result.nonlink == NonlinkPlan::Incremental &&
                    equal_nonlink(result.report, validate_mapping(random_problem, mapping)), "random model differential");
      if (trial % 2 == 0) check_nonlink(engine.commit(), "random commit");
      else engine.rollback();
    }
  }
  auto boundary = problem;
  boundary.functions[0].memory_bytes = std::numeric_limits<std::uint64_t>::max() - 3;
  boundary.functions[1].memory_bytes = 3;
  boundary.functions[2].memory_bytes = 0;
  boundary.functions[3].memory_bytes = 0;
  RouteOptions boundary_options; boundary_options.nonlink.memory = true;
  RouteEngine boundary_engine(boundary, nonlink_mapping(0), boundary_options);
  const auto boundary_mapping = nonlink_mapping(3);
  const auto boundary_result = boundary_engine.evaluate(boundary_mapping);
  check_nonlink(boundary_result.nonlink == NonlinkPlan::Incremental &&
                equal_nonlink(boundary_result.report, validate_mapping(boundary, boundary_mapping)), "exact uint64 boundary");
  auto malformed = boundary_mapping;
  malformed.assignments.push_back(malformed.assignments.front());
  const auto malformed_result = boundary_engine.evaluate(malformed);
  check_nonlink(malformed_result.plan == Plan::FullFallback &&
                malformed_result.nonlink == NonlinkPlan::FullFallback &&
                malformed_result.nonlink_fallback_reason == NonlinkFallbackReason::CandidateShape &&
                equal_nonlink(malformed_result.report, validate_mapping(boundary, malformed)), "invalid mapping fallback");
  RouteOptions inactive_options; inactive_options.incremental = false; inactive_options.nonlink.cpu = true;
  RouteEngine inactive(problem, nonlink_mapping(0), inactive_options);
  check_nonlink(inactive.evaluate(nonlink_mapping(1)).nonlink_fallback_reason == NonlinkFallbackReason::Policy,
                "disabled policy fallback reason");
  RouteOptions recover_options; recover_options.nonlink.cpu = true;
  RouteEngine recovery(problem, {}, recover_options);
  check_nonlink(recovery.evaluate(nonlink_mapping(0)).nonlink_fallback_reason == NonlinkFallbackReason::NoState,
                "uninitialized state fallback reason");
  check_nonlink(recovery.commit(), "commit recovered state");
  check_nonlink(recovery.evaluate(nonlink_mapping(1)).nonlink == NonlinkPlan::Incremental,
                "incremental after recovery");
  auto overflow = problem;
  overflow.functions[0].memory_bytes = std::numeric_limits<std::uint64_t>::max();
  RouteOptions options; options.nonlink.memory = true;
  RouteEngine engine(overflow, nonlink_mapping(0), options);
  const auto mapping = nonlink_mapping(3);
  const auto result = engine.evaluate(mapping);
  check_nonlink(result.plan == Plan::FullFallback && result.nonlink == NonlinkPlan::FullFallback &&
                result.nonlink_fallback_reason == NonlinkFallbackReason::NonlinkBounds &&
                equal_nonlink(result.report, validate_mapping(overflow, mapping)), "overflow full fallback");
  MappingProblem cpu_overflow;
  cpu_overflow.scenarios = {{"s"}};
  cpu_overflow.nodes = {{"n", 1, 1, {}, {}, "d"}};
  FunctionMapping cpu_mapping;
  for (unsigned index = 0; index < 6; ++index) {
    const auto id = "cpu" + std::to_string(index);
    cpu_overflow.functions.push_back({id, 1, 0, {"n"}, {}, "", {{"s", 1}},
                                      {{"s", "n", maximum_model_time_ns}}});
    cpu_mapping.assignments.push_back({id, "n"});
  }
  RouteOptions cpu_options; cpu_options.nonlink.cpu = true;
  RouteEngine cpu_engine(cpu_overflow, cpu_mapping, cpu_options);
  const auto cpu_result = cpu_engine.evaluate(cpu_mapping);
  const auto cpu_issue = std::find_if(cpu_result.report.issues.begin(), cpu_result.report.issues.end(),
      [](const auto& issue) { return issue.code == MappingIssueCode::CpuCapacityExceeded; });
  check_nonlink(cpu_result.plan == Plan::FullFallback && cpu_result.nonlink == NonlinkPlan::FullFallback &&
                cpu_result.nonlink_fallback_reason == NonlinkFallbackReason::NonlinkBounds &&
                cpu_result.report.status == MappingValidationStatus::InfeasibleMapping &&
                cpu_issue != cpu_result.report.issues.end() && cpu_issue->observed_value == std::numeric_limits<std::uint64_t>::max() &&
                equal_nonlink(cpu_result.report, validate_mapping(cpu_overflow, cpu_mapping)), "CPU aggregate overflow fallback");
  auto invalid_model = cpu_overflow;
  invalid_model.functions[0].periods[0].period_ns = 0;
  RouteEngine invalid_engine(invalid_model, cpu_mapping, cpu_options);
  const auto invalid_result = invalid_engine.evaluate(cpu_mapping);
  check_nonlink(invalid_result.plan == Plan::FullFallback &&
                invalid_result.nonlink_fallback_reason == NonlinkFallbackReason::InvalidModel &&
                invalid_result.report.status == MappingValidationStatus::InvalidModel &&
                equal_nonlink(invalid_result.report, validate_mapping(invalid_model, cpu_mapping)), "invalid model fallback");
  std::cout << "PASS nonlink controls=31 random_transitions=13600 exhaustive_transitions=6561 overflow rollback\n";
}
