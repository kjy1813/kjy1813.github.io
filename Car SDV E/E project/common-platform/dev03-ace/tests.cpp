#include "ace.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::dev03;

void require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL " << message << '\n';
    std::exit(1);
  }
}

bool equal(const MappingValidationReport& a, const MappingValidationReport& b) {
  if (a.status != b.status || a.issues.size() != b.issues.size()) return false;
  for (std::size_t index = 0; index < a.issues.size(); ++index) {
    const auto& x = a.issues[index];
    const auto& y = b.issues[index];
    if (x.code != y.code || x.subject_id != y.subject_id ||
        x.scenario_id != y.scenario_id || x.observed_value != y.observed_value ||
        x.limit_value != y.limit_value) return false;
  }
  return true;
}

MappingProblem fixture() {
  MappingProblem problem;
  problem.scenarios = {{"s0"}, {"s1"}};
  problem.nodes = {{"a", 650000, 0, {}, {}, ""},
                   {"b", 650000, 0, {}, {}, ""}};
  for (int index = 0; index < 4; ++index) {
    problem.functions.push_back({"f" + std::to_string(index), 10, 0,
      {"a", "b"}, {}, "", {{"s0", 10}, {"s1", 10}},
      {{"s0", "a", 2}, {"s0", "b", 2},
       {"s1", "a", 3}, {"s1", "b", 3}}});
  }
  return problem;
}

FunctionMapping mapping(unsigned bits) {
  FunctionMapping result;
  for (unsigned index = 0; index < 4; ++index)
    result.assignments.push_back({"f" + std::to_string(index),
                                  (bits & (1U << index)) ? "b" : "a"});
  return result;
}

int main() {
  const auto problem = fixture();
  Engine engine(problem, mapping(0), {});
  for (unsigned bits = 0; bits < 16; ++bits) {
    const auto candidate = mapping(bits);
    const auto result = engine.evaluate(candidate);
    require(result.plan == Plan::Incremental, "supported incremental plan");
    require(equal(result.report, validate_mapping(problem, candidate)), "exhaustive report");
    unsigned count = 0;
    for (unsigned index = 0; index < 4; ++index) count += (bits >> index) & 1U;
    require(result.report.feasible() == (count == 2), "independent exhaustive feasibility oracle");
    engine.rollback();
    require(equal(engine.report(), validate_mapping(problem, mapping(0))), "rollback report");
  }
  auto candidate = mapping(3);
  engine.evaluate(candidate);
  engine.commit();
  require(equal(engine.report(), validate_mapping(problem, candidate)), "commit report");
  engine.evaluate(mapping(15));
  engine.rollback();
  require(equal(engine.report(), validate_mapping(problem, candidate)), "rollback after commit");
  for (unsigned base = 0; base < 16; ++base) {
    engine.evaluate(mapping(base));
    require(engine.commit(), "commit base");
    for (unsigned target = 0; target < 16; ++target) {
      const auto result = engine.evaluate(mapping(target));
      require(result.plan == Plan::Incremental &&
              equal(result.report, validate_mapping(problem, mapping(target))),
              "all assignment transitions");
      engine.rollback();
      require(equal(engine.report(), validate_mapping(problem, mapping(base))),
              "rollback preserves committed base");
    }
  }
  candidate.assignments.push_back({"f0", "a"});
  const auto invalid = engine.evaluate(candidate);
  require(invalid.plan == Plan::FullFallback &&
          equal(invalid.report, validate_mapping(problem, candidate)), "invalid mapping fallback");
  require(engine.commit(), "commit invalid candidate");
  const auto recovery = engine.evaluate(mapping(1));
  require(recovery.plan == Plan::FullFallback &&
          equal(recovery.report, validate_mapping(problem, mapping(1))), "invalid state recovery");
  require(engine.commit(), "commit recovery");
  require(engine.evaluate(mapping(2)).plan == Plan::Incremental, "incremental after recovery");
  engine.rollback();
  auto overflow = problem;
  overflow.functions[0].memory_bytes = std::numeric_limits<std::uint64_t>::max();
  overflow.functions[1].memory_bytes = 1;
  Engine overflow_engine(overflow, mapping(0), {});
  const auto overflow_result = overflow_engine.evaluate(mapping(0));
  require(overflow_result.plan == Plan::FullFallback &&
          equal(overflow_result.report, validate_mapping(overflow, mapping(0))) &&
          overflow_result.report.issues[0].code == MappingIssueCode::MemoryCapacityExceeded,
          "overflow fallback");
  auto routed = problem;
  routed.edges = {{"e0", "f0", "f1", 1, {{"s0", 1, 1}, {"s1", 1, 1}}},
                  {"e1", "f2", "f3", 1, {{"s0", 1, 1}, {"s1", 1, 1}}}};
  routed.links = {{"ab", "a", "b", 1}};
  auto routed_mapping = mapping(10);
  routed_mapping.routes = {{"e0", {"ab"}}, {"e1", {"ab"}}};
  Engine routed_engine(routed, routed_mapping, {});
  const auto routed_result = routed_engine.evaluate(routed_mapping);
  require(routed_result.plan == Plan::FullFallback &&
          equal(routed_result.report, validate_mapping(routed, routed_mapping)), "route fallback");
  require(routed_result.report.issues.size() == 2 &&
          routed_result.report.issues[0].code == MappingIssueCode::LinkBandwidthExceeded &&
          routed_result.report.issues[1].code == MappingIssueCode::LinkBandwidthExceeded,
          "shared link overflow in scenario order");
  auto bad_route = routed_mapping;
  bad_route.routes[0].link_ids = {"unknown"};
  const auto bad_route_result = routed_engine.evaluate(bad_route);
  require(bad_route_result.plan == Plan::FullFallback &&
          equal(bad_route_result.report, validate_mapping(routed, bad_route)),
          "invalid route exact fallback");
  routed.edges[0].payload_bytes = std::numeric_limits<std::uint64_t>::max();
  routed.edges[0].rates[0].messages_numerator = 2;
  Engine invalid_model(routed, routed_mapping, {});
  const auto invalid_model_result = invalid_model.evaluate(routed_mapping);
  require(invalid_model_result.plan == Plan::FullFallback &&
          invalid_model_result.report.status == MappingValidationStatus::InvalidModel &&
          equal(invalid_model_result.report, validate_mapping(routed, routed_mapping)),
          "invalid model arithmetic overflow fallback");
  Engine disabled(problem, mapping(0), {false, false});
  require(disabled.evaluate(mapping(1)).plan == Plan::FullFallback, "disabled fallback");
  Engine adaptive(problem, mapping(0), {true, true});
  require(adaptive.evaluate(mapping(15)).plan == Plan::FullFallback, "adaptive full plan");
  require(adaptive.evaluate(mapping(1)).plan == Plan::Incremental, "adaptive incremental plan");
  auto mutable_problem = problem;
  Engine owned(mutable_problem, mapping(0), {});
  mutable_problem.nodes[0].cpu_capacity_microcores = 0;
  require(equal(owned.evaluate(mapping(3)).report, validate_mapping(problem, mapping(3))),
          "owned model generation is isolated");
  std::cout << "PASS exhaustive=16 transitions=256 ordered_reports rollback overflow shared_links controls\n";
}
