#include "route_ace.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace zonalsdv::ee;
using namespace zonalsdv::ee::dev03;

void require_route(bool value, const char* message) {
  if (!value) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
bool equal_route(const MappingValidationReport& left, const MappingValidationReport& right) {
  if (left.status != right.status || left.issues.size() != right.issues.size()) return false;
  for (std::size_t index = 0; index < left.issues.size(); ++index) {
    const auto& a = left.issues[index]; const auto& b = right.issues[index];
    if (a.code != b.code || a.subject_id != b.subject_id || a.scenario_id != b.scenario_id ||
        a.observed_value != b.observed_value || a.limit_value != b.limit_value) return false;
  }
  return true;
}
MappingProblem route_problem() {
  MappingProblem p;
  p.scenarios = {{"s0"}, {"s1"}};
  p.nodes = {{"a", 100000, 0, {}, {}, "x"}, {"b", 100000, 0, {}, {}, "x"},
             {"c", 100000, 0, {}, {}, "y"}};
  p.functions = {{"f0", 10, 1, {"a"}, {"foo"}, "", {{"s0", 10}, {"s1", 10}},
                  {{"s0", "a", 2}, {"s1", "a", 2}}},
                 {"f1", 10, 1, {"b"}, {}, "", {{"s0", 10}, {"s1", 10}},
                  {{"s0", "b", 2}, {"s1", "b", 2}}},
                 {"f2", 10, 1, {"a"}, {}, "", {{"s0", 10}, {"s1", 10}},
                  {{"s0", "a", 2}, {"s1", "a", 2}}}};
  p.edges = {{"e0", "f0", "f1", 2, {{"s0", 2, 1}, {"s1", 1, 1}}},
             {"e1", "f2", "f1", 2, {{"s0", 2, 1}, {"s1", 1, 1}}}};
  p.links = {{"ab", "a", "b", 3}, {"ac", "a", "c", 3}, {"cb", "c", "b", 3}};
  p.relations = {{FunctionRelationKind::SeparateFailureDomain, {"f0", "f1"}}};
  return p;
}
FunctionMapping route_mapping(unsigned bits) {
  return {{{"f0", "a"}, {"f1", "b"}, {"f2", "a"}},
          {{"e0", (bits & 1) ? std::vector<std::string>{"ac", "cb"} : std::vector<std::string>{"ab"}},
           {"e1", (bits & 2) ? std::vector<std::string>{"ac", "cb"} : std::vector<std::string>{"ab"}}}};
}
FunctionMapping exhaustive_mapping(unsigned assignments, unsigned alternatives) {
  FunctionMapping result;
  const std::vector<std::string> nodes = {"a", "b"};
  for (unsigned function = 0; function < 3; ++function)
    result.assignments.push_back({"f" + std::to_string(function), nodes[(assignments >> function) & 1U]});
  const unsigned sources[] = {0, 2};
  for (unsigned edge = 0; edge < 2; ++edge) {
    const auto& source = result.assignments[sources[edge]].node_id;
    const auto& destination = result.assignments[1].node_id;
    std::vector<std::string> links;
    if (source != destination) {
      if ((alternatives >> edge) & 1U) links = {source + "c", "c" + destination};
      else links = {source + destination};
    }
    result.routes.push_back({"e" + std::to_string(edge), std::move(links)});
  }
  return result;
}
int main() {
  auto p = route_problem();
  for (bool fusion : {false, true}) {
    RouteEngine engine(p, route_mapping(0), {true, false, fusion});
    for (unsigned base = 0; base < 4; ++base) {
      engine.evaluate(route_mapping(base)); require_route(engine.commit(), "commit base");
      for (unsigned target = 0; target < 4; ++target) {
        auto candidate = route_mapping(target); auto result = engine.evaluate(candidate);
        require_route(result.plan == Plan::Incremental, "route incremental");
        require_route(equal_route(result.report, validate_mapping(p, candidate)), "ordered route differential");
        std::size_t bandwidth_issues = 0;
        for (const auto& issue : result.report.issues)
          if (issue.code == MappingIssueCode::LinkBandwidthExceeded) ++bandwidth_issues;
        const std::size_t expected[] = {2, 3, 3, 4};
        require_route(bandwidth_issues == expected[target], "independent shared-link oracle");
        engine.rollback();
        require_route(equal_route(engine.report(), validate_mapping(p, route_mapping(base))), "rollback");
      }
    }
    auto invalid = route_mapping(0); invalid.routes[0].link_ids = {"invalid"};
    auto result = engine.evaluate(invalid);
    require_route(result.plan == Plan::FullFallback && equal_route(result.report, validate_mapping(p, invalid)), "bad route fallback");
    auto changed = route_mapping(0); changed.assignments[0].node_id = "b";
    changed.routes[0].link_ids.clear();
    result = engine.evaluate(changed);
    require_route(result.plan == Plan::Incremental && equal_route(result.report, validate_mapping(p, changed)), "assignment delta");
  }
  auto overflow = p; overflow.edges[0].payload_bytes = std::numeric_limits<std::uint64_t>::max();
  overflow.edges[0].rates[0].messages_numerator = 1;
  RouteEngine unsafe(overflow, route_mapping(0), {});
  auto result = unsafe.evaluate(route_mapping(1));
  require_route(result.plan == Plan::FullFallback && equal_route(result.report, validate_mapping(overflow, route_mapping(1))), "traffic bound fallback");
  RouteOptions bounded_options;
  bounded_options.nonlink.cpu = true;
  RouteEngine bounded(overflow, route_mapping(0), bounded_options);
  const auto bounded_result = bounded.evaluate(route_mapping(1));
  require_route(bounded_result.nonlink_fallback_reason == NonlinkFallbackReason::RouteBounds &&
                equal_route(bounded_result.report, validate_mapping(overflow, route_mapping(1))), "route numeric fallback reason");
  auto memory_overflow = p;
  memory_overflow.functions[0].memory_bytes = std::numeric_limits<std::uint64_t>::max();
  RouteEngine memory_engine(memory_overflow, route_mapping(0), {});
  auto moved = route_mapping(0);
  moved.assignments[0].node_id = "b";
  moved.routes[0].link_ids.clear();
  const auto moved_result = memory_engine.evaluate(moved);
  require_route(moved_result.plan == Plan::Incremental &&
                equal_route(moved_result.report, validate_mapping(memory_overflow, moved)),
                "assignment with ordered memory overflow");
  RouteEngine adaptive(p, route_mapping(0), {true, true, true});
  const auto closure = adaptive.ir().closure({0}, {});
  require_route(closure.edges.size() == 1 && closure.edges[0] == 0 && closure.groups.size() == 9,
                "conservative incident closure");
  require_route(route_constraint_ir_version == 2 &&
                std::find(closure.resources.begin(), closure.resources.end(), IrResource::MemoryLoad) != closure.resources.end() &&
                std::find(closure.resources.begin(), closure.resources.end(), IrResource::LinkLoad) != closure.resources.end() &&
                std::find(closure.resources.begin(), closure.resources.end(), IrResource::ObjectiveValue) != closure.resources.end(),
                "IR read write transitive closure");
  const auto route_closure = adaptive.ir().closure({}, {0});
  require_route(std::find(route_closure.resources.begin(), route_closure.resources.end(), IrResource::ValidatedRoutes) != route_closure.resources.end() &&
                std::find(route_closure.resources.begin(), route_closure.resources.end(), IrResource::LinkLoad) != route_closure.resources.end() &&
                std::find(route_closure.resources.begin(), route_closure.resources.end(), IrResource::CpuLoad) == route_closure.resources.end(),
                "route resources exclude CPU load");
  const auto invalid_closure = adaptive.ir().closure({99}, {});
  require_route(invalid_closure.edges.size() == 2 && invalid_closure.groups.size() == 9,
                "unknown dependency closes over all");
  require_route(adaptive.evaluate(route_mapping(3)).plan == Plan::FullFallback, "adaptive full");
  require_route(adaptive.evaluate(route_mapping(1)).plan == Plan::Incremental, "adaptive incremental");
  p.links.push_back({"ba", "b", "a", 3});
  p.links.push_back({"bc", "b", "c", 3});
  p.links.push_back({"ca", "c", "a", 3});
  for (bool fusion : {false, true}) {
    RouteEngine all(p, exhaustive_mapping(0, 0), {true, false, fusion});
    for (unsigned base = 0; base < 32; ++base) {
      all.evaluate(exhaustive_mapping(base / 4, base % 4));
      require_route(all.commit(), "exhaustive base commit");
      for (unsigned target = 0; target < 32; ++target) {
        const auto candidate = exhaustive_mapping(target / 4, target % 4);
        const auto got = all.evaluate(candidate);
        require_route(got.plan == Plan::Incremental && equal_route(got.report, validate_mapping(p, candidate)),
                      "exhaustive mixed assignment and route transition");
        all.rollback();
      }
    }
  }
  for (bool fusion : {false, true}) {
    RouteOptions options{true, false, fusion};
    options.nonlink = {true, true, true, true, true};
    RouteEngine all(p, exhaustive_mapping(0, 0), options);
    for (unsigned base = 0; base < 32; ++base) {
      all.evaluate(exhaustive_mapping(base / 4, base % 4));
      require_route(all.commit(), "mixed nonlink base commit");
      for (unsigned target = 0; target < 32; ++target) {
        const auto candidate = exhaustive_mapping(target / 4, target % 4);
        const auto got = all.evaluate(candidate);
        require_route(got.nonlink == NonlinkPlan::Incremental &&
                      equal_route(got.report, validate_mapping(p, candidate)), "mixed nonlink and shared link transition");
        all.rollback();
      }
    }
  }
  std::cout << "PASS route transitions=4128 fusion=2 fallback overflow rollback ordered\n";
}
