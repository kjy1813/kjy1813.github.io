#include "ee/mapping_solver.hpp"
#include "../src/mapping_solver_internal.hpp"
#include "../src/mapping_solver_cfgr_cache.hpp"
#include "../src/mapping_solver_cfgr_cpu_dependency.hpp"
#include "../src/mapping_solver_cfgr_finalization.hpp"
#include "../src/mapping_solver_incremental_objective.hpp"
#include "../src/mapping_solver_search_internal.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <vector>

namespace {
using namespace zonalsdv::ee;
int failures = 0;

void check(bool condition, const char* description) {
  if (condition) std::cout << "PASS: " << description << '\n';
  else { std::cerr << "FAIL: " << description << '\n'; ++failures; }
}

MappingSolverInput fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n0", 1'000'000, 1'000'000, {}, {}, "d0"},
                  {"n1", 1'000'000, 1'000'000, {}, {}, "d1"},
                  {"n2", 1'000'000, 1'000'000, {}, {}, "d2"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  const auto anchor = [&periods](const char* id, const char* node) {
    return FunctionSpec{id, 1'000'000, 1, {node}, {}, "", periods,
                       {{"scenario", node, 200'000}}};
  };
  const auto movable = [&periods](const char* id, std::vector<std::string> nodes) {
    std::vector<FunctionCpuCost> costs;
    for (const auto& node : nodes) costs.push_back({"scenario", node, 800'000});
    return FunctionSpec{id, 1'000'000, 1, std::move(nodes), {}, "", periods,
                        std::move(costs)};
  };
  problem.functions = {anchor("anchor0", "n0"), anchor("anchor1", "n1"),
                       anchor("anchor2", "n2"), movable("A", {"n0", "n1"}),
                       movable("B", {"n1", "n2"}), movable("C", {"n2", "n0"})};
  problem.edges = {{"A-edge", "A", "anchor1", 10'000, {{"scenario", 1, 1}}},
                  {"B-edge", "B", "anchor2", 10'000, {{"scenario", 1, 1}}},
                  {"C-edge", "C", "anchor0", 10'000, {{"scenario", 1, 1}}}};
  problem.links = {{"0-1", "n0", "n1", 1'000'000},
                   {"1-2", "n1", "n2", 1'000'000},
                   {"2-0", "n2", "n0", 1'000'000},
                   {"0-2", "n0", "n2", 1'000'000},
                   {"2-1", "n2", "n1", 1'000'000}};
  return {std::move(problem),
           {{"A-edge", {{0, 1, {"0-1"}}, {0, 1, {"0-2", "2-1"}},
                         {1, 1, {}}}},
           {"B-edge", {{1, 2, {"1-2"}}, {2, 2, {}}}},
           {"C-edge", {{2, 0, {"2-0"}}, {0, 0, {}}}}},
          {SolverObjectiveKind::NominalWeightedMean, {{"scenario", 1}}, 0, 1,
           1'000'000, 1'000'000}};
}

MappingSolverInput chained_fixture() {
  MappingProblem problem;
  problem.scenarios = {{"scenario"}};
  problem.nodes = {{"n0", 4'000'000, 10'000'000, {}, {}, "d0"},
                  {"n1", 100'000'000, 10'000'000, {}, {}, "d1"}};
  const std::vector<FunctionPeriod> periods = {{"scenario", 1'000'000}};
  const auto function = [&periods](const char* id) {
    return FunctionSpec{id, 1'000'000, 1, {"n0", "n1"}, {}, "", periods,
                        {{"scenario", "n0", 1'000'000},
                         {"scenario", "n1", 1'000'000}}};
  };
  problem.functions = {function("F0"), function("F1"), function("F2"), function("F3")};
  return {std::move(problem), {},
          {SolverObjectiveKind::NominalWeightedMean, {{"scenario", 1}}, 1, 0,
           1'000'000, 1'000'000}};
}

std::vector<std::vector<std::size_t>> independent_route_choices(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment) {
  std::vector<std::vector<std::size_t>> choices;
  for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
    const auto& model_edge = input.problem.edges[edge];
    std::size_t source = 0;
    std::size_t destination = 0;
    for (std::size_t function = 0; function < input.problem.functions.size(); ++function) {
      if (input.problem.functions[function].id == model_edge.source_function_id) source = function;
      if (input.problem.functions[function].id == model_edge.destination_function_id) destination = function;
    }
    const auto source_node = assignment[source];
    const auto destination_node = assignment[destination];
    std::vector<std::size_t> matches;
    for (std::size_t route = 0; route < input.route_candidates[edge].candidates.size(); ++route) {
      const auto& candidate = input.route_candidates[edge].candidates[route];
      if (candidate.source_node_index == source_node &&
          candidate.destination_node_index == destination_node) {
        if (source_node == destination_node && !candidate.link_ids.empty()) continue;
        if (source_node != destination_node && candidate.link_ids.empty()) continue;
        matches.push_back(route);
      }
    }
    choices.push_back(std::move(matches));
  }
  return choices;
}

std::vector<std::vector<std::size_t>> independent_route_vectors(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment) {
  const auto choices = independent_route_choices(input, assignment);
  for (const auto& choice : choices) if (choice.empty()) return {};
  std::vector<std::vector<std::size_t>> vectors;
  std::vector<std::size_t> positions(choices.size());
  bool more = true;
  while (more) {
    std::vector<std::size_t> routes;
    for (std::size_t edge = 0; edge < choices.size(); ++edge)
      routes.push_back(choices[edge][positions[edge]]);
    vectors.push_back(std::move(routes));
    more = false;
    for (std::size_t reverse = positions.size(); reverse > 0; --reverse) {
      const auto edge = reverse - 1;
      if (++positions[edge] < choices[edge].size()) { more = true; break; }
      positions[edge] = 0;
    }
  }
  return vectors;
}

bool independent_feasible(const MappingSolverInput& input,
                          const std::vector<std::size_t>& assignment) {
  if (assignment.size() != input.problem.functions.size()) return false;
  std::vector<std::uint64_t> loads(input.problem.nodes.size());
  for (std::size_t function = 0; function < assignment.size(); ++function) {
    if (assignment[function] >= input.problem.nodes.size()) return false;
    const auto& spec = input.problem.functions[function];
    const auto& node = input.problem.nodes[assignment[function]];
    if (std::find(spec.allowed_nodes.begin(), spec.allowed_nodes.end(), node.id) ==
        spec.allowed_nodes.end()) return false;
    std::uint64_t execution = 0;
    for (const auto& cost : spec.cpu_costs)
      if (cost.scenario_id == "scenario" && cost.node_id == node.id) execution = cost.execution_ns_per_job;
    std::uint64_t period = 0;
    for (const auto& value : spec.periods)
      if (value.scenario_id == "scenario") period = value.period_ns;
    if (period == 0) return false;
    loads[assignment[function]] +=
        (execution * cpu_capacity_scale_microcores + period - 1) / period;
  }
  for (std::size_t node = 0; node < loads.size(); ++node)
    if (loads[node] > input.problem.nodes[node].cpu_capacity_microcores) return false;
  return !independent_route_vectors(input, assignment).empty();
}

bool independent_route_feasible(const MappingSolverInput& input,
                                const std::vector<std::size_t>& assignment,
                                const std::vector<std::size_t>& routes) {
  if (routes.size() != input.problem.edges.size()) return false;
  std::vector<std::uint64_t> link_loads(input.problem.links.size());
  for (std::size_t edge = 0; edge < routes.size(); ++edge) {
    if (routes[edge] >= input.route_candidates[edge].candidates.size()) return false;
    const auto& model_edge = input.problem.edges[edge];
    std::size_t source = 0;
    std::size_t destination = 0;
    for (std::size_t function = 0; function < input.problem.functions.size(); ++function) {
      if (input.problem.functions[function].id == model_edge.source_function_id) source = function;
      if (input.problem.functions[function].id == model_edge.destination_function_id) destination = function;
    }
    const auto& route = input.route_candidates[edge].candidates[routes[edge]];
    if (route.source_node_index != assignment[source] ||
        route.destination_node_index != assignment[destination]) return false;
    auto current = input.problem.nodes[route.source_node_index].id;
    std::uint64_t traffic = (model_edge.payload_bytes * model_edge.rates.front().messages_numerator +
                             model_edge.rates.front().messages_denominator - 1) /
                            model_edge.rates.front().messages_denominator;
    for (const auto& link_id : route.link_ids) {
      std::size_t link_index = input.problem.links.size();
      for (std::size_t link = 0; link < input.problem.links.size(); ++link)
        if (input.problem.links[link].id == link_id) link_index = link;
      if (link_index == input.problem.links.size() ||
          input.problem.links[link_index].source_node_id != current) return false;
      current = input.problem.links[link_index].destination_node_id;
      link_loads[link_index] += traffic;
    }
    if (current != input.problem.nodes[route.destination_node_index].id) return false;
  }
  for (std::size_t link = 0; link < link_loads.size(); ++link)
    if (link_loads[link] > input.problem.links[link].bandwidth_bytes_per_second) return false;
  return true;
}

MappingSolverObjectiveValue independent_objective(
    const MappingSolverInput& input, const std::vector<std::size_t>& assignment,
    const std::vector<std::size_t>& routes) {
  std::uint64_t peak = 0;
  std::vector<std::uint64_t> loads(input.problem.nodes.size());
  for (std::size_t function = 0; function < assignment.size(); ++function) {
    const auto& spec = input.problem.functions[function];
    const auto& node = input.problem.nodes[assignment[function]];
    std::uint64_t execution = 0;
    for (const auto& cost : spec.cpu_costs)
      if (cost.scenario_id == "scenario" && cost.node_id == node.id) execution = cost.execution_ns_per_job;
    loads[assignment[function]] +=
        (execution * cpu_capacity_scale_microcores + spec.periods.front().period_ns - 1) /
        spec.periods.front().period_ns;
  }
  for (std::size_t node = 0; node < loads.size(); ++node) {
    const auto capacity = input.problem.nodes[node].cpu_capacity_microcores;
    const auto utilization = (loads[node] * mapping_cost_scale_ppm + capacity - 1) /
                             capacity;
    peak = std::max(peak, utilization);
  }
  std::vector<std::uint64_t> link_loads(input.problem.links.size());
  for (std::size_t edge = 0; edge < routes.size(); ++edge) {
    const auto& model_edge = input.problem.edges[edge];
    const auto& route = input.route_candidates[edge].candidates[routes[edge]];
    const auto rate = model_edge.rates.front();
    const auto traffic = (model_edge.payload_bytes * rate.messages_numerator +
                          rate.messages_denominator - 1) / rate.messages_denominator;
    for (const auto& link_id : route.link_ids)
      for (std::size_t link = 0; link < input.problem.links.size(); ++link)
        if (input.problem.links[link].id == link_id) link_loads[link] += traffic;
  }
  std::uint64_t traffic = 0;
  for (const auto load : link_loads) traffic += load;
  const std::uint64_t weight_sum = input.objective.scenario_weights.front().weight;
  const std::uint64_t cpu_stat = peak * weight_sum;
  MappingSolverObjectiveValue value;
  value.scenario_peak_cpu_ppm = {peak};
  value.scenario_routed_traffic_bytes_per_second = {traffic};
  value.numerator = input.objective.cpu_weight * cpu_stat *
                        input.objective.traffic_scale_bytes_per_second +
                    input.objective.traffic_weight * traffic *
                        input.objective.cpu_scale_ppm;
  value.denominator = weight_sum * input.objective.cpu_scale_ppm *
                      input.objective.traffic_scale_bytes_per_second;
  return value;
}

bool same_objective(const MappingSolverObjectiveValue& left,
                    const MappingSolverObjectiveValue& right) {
  return left.numerator == right.numerator && left.denominator == right.denominator &&
         left.scenario_peak_cpu_ppm == right.scenario_peak_cpu_ppm &&
         left.scenario_routed_traffic_bytes_per_second ==
             right.scenario_routed_traffic_bytes_per_second;
}

void test_multi_move_matches_independent_exhaustive_optimum() {
  const auto input = fixture();
  const std::vector<std::size_t> seed{0, 1, 2, 0, 1, 2};
  const auto initial_routes = independent_route_vectors(input, seed).front();
  const auto initial_objective = independent_objective(input, seed, initial_routes);
  std::uint64_t feasible = 0;
  std::optional<MappingSolverObjectiveValue> optimum;
  std::uint64_t route_candidates_enumerated = 0;
  for (std::size_t a = 0; a < 2; ++a) {
    for (std::size_t b = 1; b < 3; ++b) {
      for (std::size_t c : {std::size_t{2}, std::size_t{0}}) {
        auto assignment = seed;
        assignment[3] = a; assignment[4] = b; assignment[5] = c;
        for (const auto& routes : independent_route_vectors(input, assignment)) {
          ++route_candidates_enumerated;
          if (!independent_feasible(input, assignment) ||
              !independent_route_feasible(input, assignment, routes)) continue;
          ++feasible;
          const auto objective = independent_objective(input, assignment, routes);
          if (!optimum.has_value() || objective.numerator < optimum->numerator)
            optimum = objective;
        }
      }
    }
  }
  check(independent_feasible(input, seed) && feasible == 3 &&
            route_candidates_enumerated == 12,
        "independent fixture exhaustively enumerates all placement/route combinations");
  for (std::size_t function = 3; function < 6; ++function) {
    auto one_move = seed;
    one_move[function] = function == 3 ? 1 : function == 4 ? 2 : 0;
    check(!independent_feasible(input, one_move),
          "each single move is rejected by the full validator");
  }
  const std::vector<std::vector<std::size_t>> pairs{{3, 4}, {3, 5}, {4, 5}};
  for (const auto& pair : pairs) {
    auto two_move = seed;
    two_move[pair[0]] = pair[0] == 3 ? 1 : pair[0] == 4 ? 2 : 0;
    two_move[pair[1]] = pair[1] == 3 ? 1 : pair[1] == 4 ? 2 : 0;
    check(!independent_feasible(input, two_move),
          "each two-function move is rejected by the full validator");
  }
  const auto result = cfgr_conflict_graph_guided_multi_reallocation(
      input, {seed}, {64, 64, 64, 3, 60'000'000'000ULL, {}});
  check(result.status == CfgrSearchStatus::CandidateFound && result.candidate.has_value() &&
            result.candidate->validation->feasible() && result.selected_function_group.size() == 3,
        "graph-guided bounded CFGR finds a validated simultaneous three-function move");
  check(same_objective(*result.candidate->objective, *optimum) &&
            result.candidate->mapping.has_value() &&
            validate_mapping(input.problem, *result.candidate->mapping).feasible() &&
            result.assignment_candidates_examined <= 64 &&
            result.route_candidate_evaluations <= 64 && result.conflict_graph.empty() &&
            !result.structural_adjacency.empty() &&
            result.initialization_assignment_candidates == 1 &&
            result.initialization_route_candidate_evaluations == 2,
        "CFGR matches the exhaustive optimum and separates structural adjacency from violations");
  const auto full_candidate = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);
  check(full_candidate.status == SolverCandidateStatus::Feasible &&
            same_objective(*full_candidate.objective, *result.candidate->objective),
        "all incremental objective fields equal from-scratch evaluation");
  check(result.candidate->objective->numerator < initial_objective.numerator &&
            result.structural_adjacency.front().first_function_index <=
                result.structural_adjacency.front().second_function_index,
        "the graph is deterministic and the multi-move strictly improves the seed");
}

void test_infeasible_seed_and_boundaries() {
  const auto input = fixture();
  auto no_routes = input;
  for (auto& route_set : no_routes.route_candidates) route_set.candidates.clear();
  const auto no_route_result = cfgr_conflict_graph_guided_multi_reallocation(
      no_routes, {{0, 1, 2, 0, 1, 2}}, {64, 64, 64, 2, 60'000'000'000ULL, {}});
  check(no_route_result.status == CfgrSearchStatus::NoRouteCandidate &&
            !no_route_result.candidate.has_value() &&
            no_route_result.function_groups_examined > 0 &&
            no_route_result.assignments_without_route_candidates > 0,
        "all route-less assignments report NoRouteCandidate after bounded enumeration");
  const std::vector<std::size_t> infeasible_seed{0, 1, 2, 0, 1, 1};
  const auto repaired = cfgr_conflict_graph_guided_multi_reallocation(
      input, {infeasible_seed}, {64, 64, 64, 3, 60'000'000'000ULL, {}});
  check(repaired.status == CfgrSearchStatus::CandidateFound && repaired.candidate.has_value() &&
            repaired.candidate->validation->feasible() && repaired.infeasible_candidates > 0,
        "an infeasible no-route seed is repaired before incremental state is created");

  const auto expired = cfgr_conflict_graph_guided_multi_reallocation(
      input, {{0, 1, 2, 0, 1, 2}},
      {64, 64, 64, 3, 0, {}});
  check(expired.status == CfgrSearchStatus::SearchLimitReached &&
            expired.wall_time_limit_reached && !expired.candidate.has_value(),
        "wall-time zero is a hard bounded status before candidate work");
  std::size_t clock_calls = 0;
  CfgrMultiSearchLimits crossed{0, 64, 64, 2, 1, {}};
  crossed.wall_clock_ns = [&clock_calls] {
    return clock_calls++ < 3 ? std::uint64_t{0} : std::uint64_t{2};
  };
  crossed.overall_clock_ns = [] { return std::uint64_t{0}; };
  const auto crossed_result = cfgr_conflict_graph_guided_multi_reallocation(
      input, {{0, 1, 2, 0, 1, 2}}, crossed);
  check(crossed_result.status == CfgrSearchStatus::SearchLimitReached &&
            crossed_result.wall_time_limit_reached && crossed_result.candidate.has_value(),
        "injectable clock catches a deadline crossed by final evaluation");

  auto collision = input;
  collision.problem.nodes[0].id = "A";
  collision.problem.nodes[0].cpu_capacity_microcores = 900'000;
  for (auto& function : collision.problem.functions) {
    for (auto& node : function.allowed_nodes) if (node == "n0") node = "A";
    for (auto& cost : function.cpu_costs) if (cost.node_id == "n0") cost.node_id = "A";
  }
  for (auto& link : collision.problem.links) {
    if (link.source_node_id == "n0") link.source_node_id = "A";
    if (link.destination_node_id == "n0") link.destination_node_id = "A";
  }
  const auto collision_result = cfgr_conflict_graph_guided_multi_reallocation(
      collision, {{0, 1, 2, 0, 1, 2}},
      {64, 64, 64, 3, 60'000'000'000ULL, {}});
  bool typed_node_edge = false;
  bool generic_edge_without_code = false;
  for (const auto& edge : collision_result.conflict_graph) {
    if (edge.issue_code.has_value() && *edge.issue_code == MappingIssueCode::CpuCapacityExceeded &&
        edge.first_function_index == 0 && edge.second_function_index == 3)
      typed_node_edge = true;
  }
  for (const auto& edge : collision_result.structural_adjacency)
    if ((edge.kind == CfgrConflictKind::SharedNodeResource ||
         edge.kind == CfgrConflictKind::RouteCoupling) && !edge.issue_code.has_value())
      generic_edge_without_code = true;
  check(typed_node_edge && generic_edge_without_code,
        "colliding node/function IDs resolve typed node issues without fabricating generic codes");

  const ScenarioAwareSearchLimits local_limits{64, 100, 60'000'000'000ULL, true, 0, false, 0};
  const auto local = scenario_aware_local_search(
      input, local_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  auto three_limits = local_limits;
  three_limits.maximum_three_function_move_combinations = 64;
  three_limits.incremental_objective_enabled = true;
  const auto generic = scenario_aware_local_search(
      input, three_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  auto four_limits = three_limits;
  four_limits.maximum_three_function_move_combinations = 0;
  four_limits.maximum_four_function_move_combinations = 64;
  const auto four = scenario_aware_local_search(
      input, four_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  const auto baseline_seed = std::vector<std::size_t>{0, 1, 2, 0, 1, 2};
  const auto baseline_initial = independent_objective(
      input, baseline_seed, independent_route_vectors(input, baseline_seed).front());
  const auto baseline_cycle = std::vector<std::size_t>{0, 1, 2, 1, 2, 0};
  const auto baseline_optimum = independent_objective(
      input, baseline_cycle, independent_route_vectors(input, baseline_cycle).front());
  check(local.status == ScenarioAwareSearchStatus::CandidateFound &&
            generic.status == ScenarioAwareSearchStatus::CandidateFound &&
            four.status == ScenarioAwareSearchStatus::CandidateFound &&
            local.candidate_evaluations <= 64 && generic.candidate_evaluations <= 64 &&
            four.candidate_evaluations <= 64 && local.objective.has_value() &&
            generic.objective.has_value() && four.objective.has_value() &&
            same_objective(*local.objective, baseline_initial) &&
            same_objective(*four.objective, baseline_initial) &&
            same_objective(*generic.objective, baseline_optimum) && local.profile.has_value() &&
            generic.profile.has_value() && four.profile.has_value() &&
            local.profile->validator_calls == local.candidate_evaluations &&
            generic.profile->validator_calls == generic.candidate_evaluations &&
            four.profile->validator_calls == four.candidate_evaluations,
        "matched baselines record equal caps, direct quality, and actual validator work");
}

void test_from_input_initialization_and_selected_route_link_incidence() {
  auto single = fixture();
  single.problem.nodes[1].cpu_capacity_microcores = 2'000'000;
  for (auto& cost : single.problem.functions[4].cpu_costs)
    if (cost.node_id == "n2") cost.execution_ns_per_job = 2'000'000;
  for (auto& cost : single.problem.functions[5].cpu_costs)
    if (cost.node_id == "n0") cost.execution_ns_per_job = 2'000'000;
  const auto from_input = cfgr_conflict_graph_guided_multi_from_input(
      single, {64, 64, 64, 3, 60'000'000'000ULL, {}});
  const std::vector<std::size_t> single_target{0, 1, 2, 1, 1, 2};
  const auto single_expected = independent_objective(
      single, single_target, independent_route_vectors(single, single_target).front());
  const auto from_input_full = mapping_from_solver_indices(
      single, from_input.assignment_node_indices, from_input.route_candidate_indices);
  const ScenarioAwareSearchLimits single_baseline_limits{
      64, 100, 60'000'000'000ULL, true, 64, true, 64};
  const auto single_local = scenario_aware_local_search(
      single, single_baseline_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  auto single_generic_limits = single_baseline_limits;
  single_generic_limits.maximum_four_function_move_combinations = 0;
  const auto single_generic = scenario_aware_local_search(
      single, single_generic_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  const auto single_four = scenario_aware_local_search(
      single, single_baseline_limits, ScenarioAwareSearchStart{{0, 1, 2, 0, 1, 2}});
  check((from_input.status == CfgrSearchStatus::CandidateFound ||
         from_input.status == CfgrSearchStatus::SearchLimitReached) &&
            from_input.candidate.has_value() && from_input.candidate->validation->feasible() &&
            from_input.selected_function_group.empty() &&
            from_input.assignment_node_indices[3] == 1 &&
            same_objective(*from_input.candidate->objective, single_expected) &&
            from_input_full.status == SolverCandidateStatus::Feasible &&
            same_objective(*from_input_full.objective, *from_input.candidate->objective) &&
            from_input.initialization_assignment_candidates == 1 &&
            from_input.initialization_route_candidate_evaluations == 2 &&
            from_input.route_candidate_evaluations >
                from_input.initialization_route_candidate_evaluations &&
            from_input.assignment_candidates_examined <= 64 &&
            from_input.route_candidate_evaluations <= 64 &&
            from_input.wall_elapsed_ns <= 60'000'000'000ULL &&
            single_local.status == ScenarioAwareSearchStatus::CandidateFound &&
            single_generic.status == ScenarioAwareSearchStatus::CandidateFound &&
            single_four.status == ScenarioAwareSearchStatus::CandidateFound &&
            single_local.objective.has_value() && single_generic.objective.has_value() &&
            single_four.objective.has_value() &&
            same_objective(*single_local.objective, single_expected) &&
            same_objective(*single_generic.objective, single_expected) &&
            same_objective(*single_four.objective, single_expected) &&
            single_local.candidate_evaluations <= 64 &&
            single_generic.candidate_evaluations <= 64 &&
            single_four.candidate_evaluations <= 64 &&
            single_local.profile.has_value() && single_generic.profile.has_value() &&
            single_four.profile.has_value() &&
            single_local.profile->validator_calls == single_local.candidate_evaluations &&
            single_generic.profile->validator_calls == single_generic.candidate_evaluations &&
            single_four.profile->validator_calls == single_four.candidate_evaluations,
        "from-input matches independent objective/full verification and matched baselines");

  auto selected_route = fixture();
  selected_route.problem.links[3].bandwidth_bytes_per_second = 5'000;
  selected_route.problem.links.push_back({"1-0", "n1", "n0", 1'000'000});
  selected_route.route_candidates[1].candidates.push_back(
      {1, 2, {"1-0", "0-2"}});
  const auto routed = cfgr_conflict_graph_guided_multi_reallocation(
      selected_route, {{0, 1, 2, 1, 1, 2}},
      {64, 64, 64, 3, 60'000'000'000ULL, {}});
  bool selected_link_edge = false;
  bool wrong_unused_edge = false;
  for (const auto& edge : routed.conflict_graph) {
    if (edge.issue_code == MappingIssueCode::LinkBandwidthExceeded &&
        edge.first_function_index == 2 && edge.second_function_index == 4)
      selected_link_edge = true;
    if (edge.issue_code == MappingIssueCode::LinkBandwidthExceeded &&
        edge.first_function_index == 1 && edge.second_function_index == 3)
      wrong_unused_edge = true;
  }
  check(selected_link_edge && !wrong_unused_edge,
        "link conflicts use the selected overloaded route, not unused alternatives");
}

void test_from_input_chains_strict_improvements() {
  const auto input = chained_fixture();
  const std::vector<std::size_t> seed{0, 0, 0, 0};
  const auto initial = independent_objective(input, seed, {});
  std::size_t clock = 0;
  CfgrMultiSearchLimits limits{64, 64, 64, 1, 1'000'000, {}};
  limits.wall_clock_ns = [&clock] { return static_cast<std::uint64_t>(clock++); };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  const auto one_pass = cfgr_conflict_graph_guided_multi_reallocation(input, {seed}, limits);
  const auto result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  const std::vector<std::size_t> expected_assignment{1, 1, 1, 1};
  const auto expected = independent_objective(input, expected_assignment, {});
  const auto full = mapping_from_solver_indices(
      input, result.assignment_node_indices, result.route_candidate_indices);
  check(one_pass.status == CfgrSearchStatus::CandidateFound &&
            one_pass.assignment_node_indices == std::vector<std::size_t>{1, 0, 0, 0} &&
            one_pass.selected_function_group == std::vector<std::size_t>{0},
        "single-pass k=1 keeps deterministic first tie and cannot chain");
  check(result.status == CfgrSearchStatus::CandidateFound && result.candidate.has_value() &&
            result.candidate->validation->feasible() &&
            result.assignment_node_indices == expected_assignment &&
            same_objective(*result.candidate->objective, expected) &&
            result.candidate->objective->numerator < initial.numerator,
        "from-input k=1 chains strict improvements across all four functions");
  check(full.status == SolverCandidateStatus::Feasible &&
            same_objective(*full.objective, *result.candidate->objective) &&
            result.initialization_assignment_candidates == 1 &&
            result.initialization_route_candidate_evaluations == 1 &&
            result.assignment_candidates_examined <= 64 &&
            result.route_candidate_evaluations <= 64 &&
            result.function_groups_examined <= 64 &&
            result.wall_elapsed_ns <= 1'000'000,
        "chained from-input preserves full verification and global bounds");
  check(result.winning_conflict_graph.has_value() &&
            result.winning_structural_adjacency.has_value() &&
            result.winning_selected_function_group.has_value() &&
            result.selected_function_group.empty() &&
            *result.winning_selected_function_group == std::vector<std::size_t>{3} &&
            result.winning_structural_adjacency->size() !=
                result.structural_adjacency.size(),
        "chained from-input reports the final no-improvement group separately from the winner");
}

void test_from_input_initialization_timing() {
  const auto input = fixture();
  std::uint64_t now = 0;
  CfgrMultiSearchLimits limits{0, 64, 64, 3, 1'000, {}};
  limits.wall_clock_ns = [&now] { now += 10; return now; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  const auto result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(result.status == CfgrSearchStatus::CandidateFound && result.candidate.has_value() &&
            result.initialization_elapsed_ns == 50 && result.wall_elapsed_ns == 90,
        "from-input initialization timing includes first seed route work once");
  check(result.assignment_candidates_examined == result.initialization_assignment_candidates &&
            result.route_candidate_evaluations == result.initialization_route_candidate_evaluations &&
            result.assignment_candidates_examined == 1 &&
            result.route_candidate_evaluations == 2 &&
            result.wall_elapsed_ns >= result.initialization_elapsed_ns &&
            result.wall_elapsed_ns <= limits.maximum_wall_time_ns,
        "initialization counters and nonresetting wall cap remain consistent");
  check(!result.winning_conflict_graph.has_value() &&
            !result.winning_structural_adjacency.has_value() &&
            !result.winning_selected_function_group.has_value(),
        "from-input initial-only candidate has null winning telemetry");
}

bool same_candidate(const SolverCandidateResult& left, const SolverCandidateResult& right) {
  if (left.status != right.status || left.mapping.has_value() != right.mapping.has_value() ||
      left.validation.has_value() != right.validation.has_value() ||
      left.objective.has_value() != right.objective.has_value()) return false;
  if (left.mapping.has_value()) {
    if (left.mapping->assignments.size() != right.mapping->assignments.size() ||
        left.mapping->routes.size() != right.mapping->routes.size()) return false;
    for (std::size_t index = 0; index < left.mapping->assignments.size(); ++index) {
      const auto& first = left.mapping->assignments[index];
      const auto& second = right.mapping->assignments[index];
      if (first.function_id != second.function_id || first.node_id != second.node_id) return false;
    }
    for (std::size_t index = 0; index < left.mapping->routes.size(); ++index) {
      const auto& first = left.mapping->routes[index];
      const auto& second = right.mapping->routes[index];
      if (first.edge_id != second.edge_id || first.link_ids != second.link_ids) return false;
    }
  }
  if (left.validation.has_value()) {
    if (left.validation->status != right.validation->status ||
        left.validation->issues.size() != right.validation->issues.size()) return false;
    for (std::size_t index = 0; index < left.validation->issues.size(); ++index) {
      const auto& first = left.validation->issues[index];
      const auto& second = right.validation->issues[index];
      if (first.code != second.code || first.subject_id != second.subject_id ||
          first.scenario_id != second.scenario_id || first.observed_value != second.observed_value ||
          first.limit_value != second.limit_value) return false;
    }
  }
  return !left.objective.has_value() || same_objective(*left.objective, *right.objective);
}

bool same_edges(const std::vector<CfgrConflictEdge>& left,
                const std::vector<CfgrConflictEdge>& right) {
  if (left.size() != right.size()) return false;
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (left[index].first_function_index != right[index].first_function_index ||
        left[index].second_function_index != right[index].second_function_index ||
        left[index].kind != right[index].kind || left[index].issue_code != right[index].issue_code ||
        left[index].resource_id != right[index].resource_id) return false;
  }
  return true;
}

bool same_search(const CfgrMultiSearchResult& left, const CfgrMultiSearchResult& right) {
  const auto same_optional_edges = [](const auto& first, const auto& second) {
    return first.has_value() == second.has_value() &&
           (!first.has_value() || same_edges(*first, *second));
  };
  return left.status == right.status && left.candidate.has_value() == right.candidate.has_value() &&
      (!left.candidate.has_value() || same_candidate(*left.candidate, *right.candidate)) &&
      left.assignment_node_indices == right.assignment_node_indices &&
      left.route_candidate_indices == right.route_candidate_indices &&
      same_edges(left.conflict_graph, right.conflict_graph) &&
      same_edges(left.structural_adjacency, right.structural_adjacency) &&
      left.selected_function_group == right.selected_function_group &&
      same_optional_edges(left.winning_conflict_graph, right.winning_conflict_graph) &&
      same_optional_edges(left.winning_structural_adjacency, right.winning_structural_adjacency) &&
      left.winning_selected_function_group == right.winning_selected_function_group &&
      left.function_groups_examined == right.function_groups_examined &&
      left.assignment_candidates_examined == right.assignment_candidates_examined &&
      left.route_candidate_evaluations == right.route_candidate_evaluations &&
      left.initialization_assignment_candidates == right.initialization_assignment_candidates &&
      left.initialization_route_candidate_evaluations == right.initialization_route_candidate_evaluations &&
      left.initialization_elapsed_ns == right.initialization_elapsed_ns &&
      left.infeasible_candidates == right.infeasible_candidates &&
      left.assignments_without_route_candidates == right.assignments_without_route_candidates &&
      left.wall_elapsed_ns == right.wall_elapsed_ns &&
      left.wall_time_limit_reached == right.wall_time_limit_reached;
}

MappingSolverInput cpu_dependency_fixture() {
  auto input = chained_fixture();
  for (auto& function : input.problem.functions) function.memory_bytes = 0;
  auto extra = input.problem.functions.back();
  extra.id = "F4";
  input.problem.functions.push_back(std::move(extra));
  return input;
}

void test_cpu_dependency_exhaustive() {
  auto input = cpu_dependency_fixture();
  input.problem.nodes[0].cpu_capacity_microcores = 1'000'000;
  input.problem.nodes[1].cpu_capacity_microcores = 1'000'000;
  const detail::ValidatedSolverInputSnapshot snapshot(input);
  std::size_t compared = 0;
  bool saw_multiple_issues = false;
  for (std::size_t mask = 0; mask < 32; ++mask) {
    std::vector<std::size_t> anchor(5);
    for (std::size_t function = 0; function < anchor.size(); ++function)
      anchor[function] = (mask >> function) & 1U;
    const auto state = detail::CfgrCpuDependencyState::create(snapshot.input(), anchor, 64);
    check(state.has_value(), "CPU dependency state accepts supported anchor");
    if (!state.has_value()) continue;
    for (std::size_t function = 0; function < anchor.size(); ++function) {
      auto changed = anchor;
      changed[function] = 1 - changed[function];
      const auto full = mapping_from_solver_indices(input, changed, {});
      saw_multiple_issues = saw_multiple_issues ||
          (full.validation.has_value() && full.validation->issues.size() == 2);
      std::uint64_t full_calls = 0;
      std::uint64_t dependency_calls = 0;
      std::uint64_t feasible_verifications = 0;
      const auto partial = snapshot.candidate_with_cpu_dependency(
          changed, {}, nullptr, &*state, false, full_calls, dependency_calls,
          feasible_verifications);
      check(dependency_calls == 1 && same_candidate(full, partial) &&
                full_calls == (full.status == SolverCandidateStatus::Feasible ? 1U : 0U),
            "one-function dependency report matches full ordered validator");
      ++compared;
    }
  }
  check(compared == 160, "CPU dependency exhausts 32 anchors and 160 single-function changes");
  check(saw_multiple_issues, "CPU dependency compares multiple ordered node-capacity issues");
  const auto feasible_input = cpu_dependency_fixture();
  const detail::ValidatedSolverInputSnapshot feasible_snapshot(feasible_input);
  const auto feasible_state = detail::CfgrCpuDependencyState::create(
      feasible_snapshot.input(), {0, 0, 0, 0, 0}, 64);
  if (feasible_state.has_value()) {
    std::uint64_t full_calls = 0;
    std::uint64_t dependency_calls = 0;
    std::uint64_t verification_calls = 0;
    const auto partial = feasible_snapshot.candidate_with_cpu_dependency(
        {1, 0, 0, 0, 0}, {}, nullptr, &*feasible_state, false,
        full_calls, dependency_calls, verification_calls);
    const auto full = mapping_from_solver_indices(feasible_input, {1, 0, 0, 0, 0}, {});
    check(full.status == SolverCandidateStatus::Feasible && same_candidate(full, partial) &&
              dependency_calls == 1 && full_calls == 1 && verification_calls == 1,
          "feasible dependency candidate gets full validation before objective");
  } else {
    check(false, "feasible CPU dependency state initializes");
  }
  auto unsupported = input;
  unsupported.problem.functions[0].memory_bytes = 1;
  check(!detail::CfgrCpuDependencyState::create(unsupported, {0, 0, 0, 0, 0}, 64).has_value(),
        "CPU dependency rejects memory-dependent models");
  unsupported = input;
  unsupported.problem.relations.push_back({FunctionRelationKind::SeparateNode, {"F0", "F1"}});
  check(!detail::CfgrCpuDependencyState::create(unsupported, {0, 0, 0, 0, 0}, 64).has_value(),
        "CPU dependency rejects global relations");
  unsupported = input;
  unsupported.problem.edges.push_back({"edge", "F0", "F1", 1, {{"scenario", 1, 1}}});
  check(!detail::CfgrCpuDependencyState::create(unsupported, {0, 0, 0, 0, 0}, 64).has_value(),
        "CPU dependency rejects route dependencies");
  const auto state = detail::CfgrCpuDependencyState::create(snapshot.input(), {0, 0, 0, 0, 0}, 64);
  check(state.has_value() && !state->evaluate({1, 1, 0, 0, 0}, {}).has_value() &&
            !state->evaluate({1, 0, 0, 0, 0}, {0}).has_value(),
        "CPU dependency rejects multiple changes and route changes");
  check(!detail::CfgrCpuDependencyState::create(snapshot.input(), {0, 0, 0, 0, 0}, 1)
              ->evaluate({1, 0, 0, 0, 0}, {}).has_value(),
        "CPU dependency estimator rejects uneconomic small budgets");
}

void test_dependency_search_and_final_verification() {
  const auto input = cpu_dependency_fixture();
  CfgrMultiSearchLimits limits{64, 64, 64, 1, 1000, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  limits.incremental_objective_enabled = false;
  const auto reference = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  for (const bool incremental : {false, true}) {
    for (const bool reuse : {false, true}) {
      for (const std::size_t capacity : {std::size_t{0}, std::size_t{64}}) {
        limits.incremental_objective_enabled = incremental;
        limits.input_validation_reuse_enabled = reuse;
        limits.candidate_cache_capacity = capacity;
        limits.dependency_partial_validation_enabled = true;
        const auto arm = cfgr_conflict_graph_guided_multi_from_input(input, limits);
        check(same_search(reference, arm) && arm.dependency_partial_validation_calls > 0 &&
                  arm.final_incumbent_validation_calls == 1 && arm.final_incumbent_validation_passed,
              "dependency, objective, input reuse and cache arms match full reference");
      }
    }
  }
  limits.incremental_objective_enabled = false;
  limits.input_validation_reuse_enabled = false;
  limits.candidate_cache_capacity = 0;
  limits.dependency_partial_validation_enabled = true;
  const auto dependency = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(same_search(reference, dependency) && dependency.dependency_partial_validation_calls > 0 &&
            dependency.final_incumbent_validation_calls == 1 &&
            dependency.final_incumbent_validation_passed,
        "dependency search matches full reference and freshly verifies final incumbent");
  limits.candidate_cache_capacity = 64;
  limits.input_validation_reuse_enabled = true;
  limits.adaptive_partial_validation_enabled = true;
  const auto cached = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(same_search(reference, cached) && cached.candidate_cache_hits > 0 &&
            cached.dependency_partial_validation_calls > 0 &&
            cached.partial_validation_calls == 0 &&
            cached.final_incumbent_validation_calls == 1 && cached.final_incumbent_validation_passed,
        "combined cache and dependency path freshly verifies the returned incumbent");
  limits.candidate_cache_capacity = 0;
  limits.input_validation_reuse_enabled = false;
  limits.adaptive_partial_validation_enabled = false;
  limits.maximum_route_candidate_evaluations = 1;
  const auto limited = cfgr_conflict_graph_guided_multi_reallocation(
      input, {{1, 1, 1, 1, 1}}, limits);
  check(limited.status == CfgrSearchStatus::SearchLimitReached && limited.candidate.has_value() &&
            limited.final_incumbent_validation_calls == 1 && limited.final_incumbent_validation_passed,
        "budget-limited incumbent receives fresh final validation");
  auto unsupported = input;
  unsupported.problem.functions[0].memory_bytes = 1;
  limits.maximum_route_candidate_evaluations = 64;
  const auto fallback = cfgr_conflict_graph_guided_multi_from_input(unsupported, limits);
  check(fallback.dependency_partial_validation_calls == 0 && fallback.dependency_partial_fallbacks > 0,
        "unsupported memory model uses full feasibility fallback");
}

void test_finalization_failure_and_timing() {
  const auto input = cpu_dependency_fixture();
  CfgrMultiSearchLimits limits{64, 64, 64, 1, 1000, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  limits.candidate_cache_capacity = 2;
  const auto original = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(original.candidate.has_value(), "finalization test has an incumbent");
  if (!original.candidate.has_value()) return;
  auto failed = original;
  failed.final_incumbent_validation_calls = 0;
  failed.winning_conflict_graph = std::vector<CfgrConflictEdge>{};
  failed.winning_structural_adjacency = std::vector<CfgrConflictEdge>{};
  failed.winning_selected_function_group = std::vector<std::size_t>{0};
  failed.selected_function_group = {0};
  const MappingValidationReport failure{MappingValidationStatus::InfeasibleMapping,
      {{MappingIssueCode::CpuCapacityExceeded, "n1", "scenario", 9, 2},
       {MappingIssueCode::MemoryCapacityExceeded, "n0", std::nullopt, 8, 1}}};
  std::uint64_t fake_time = 145;
  const auto clock = [&fake_time] { const auto value = fake_time; fake_time += 6; return value; };
  bool correct_input = false;
  const auto reject = [&](const MappingProblem& problem, const FunctionMapping&) {
    correct_input = &problem == &input.problem;
    return failure;
  };
  detail::finalize_cfgr_result(failed, input, 50, 100, clock, reject);
  check(correct_input && failed.status == CfgrSearchStatus::FinalValidationFailed &&
            !failed.candidate.has_value() && failed.assignment_node_indices.empty() &&
            failed.route_candidate_indices.empty() && failed.selected_function_group.empty() &&
            !failed.winning_conflict_graph.has_value() && !failed.winning_structural_adjacency.has_value() &&
            !failed.winning_selected_function_group.has_value() &&
            failed.final_incumbent_validation_report.has_value() &&
            failed.final_incumbent_validation_report->status == MappingValidationStatus::InfeasibleMapping &&
            failed.final_incumbent_validation_report->issues.size() == 2 &&
            failed.final_incumbent_validation_report->issues[0].code == MappingIssueCode::CpuCapacityExceeded &&
            failed.final_incumbent_validation_report->issues[0].subject_id == "n1" &&
            failed.final_incumbent_validation_report->issues[0].scenario_id == "scenario" &&
            failed.final_incumbent_validation_report->issues[0].observed_value == 9 &&
            failed.final_incumbent_validation_report->issues[0].limit_value == 2 &&
            failed.final_incumbent_validation_report->issues[1].code == MappingIssueCode::MemoryCapacityExceeded &&
            failed.final_incumbent_validation_report->issues[1].subject_id == "n0" &&
            !failed.final_incumbent_validation_report->issues[1].scenario_id.has_value() &&
            failed.final_incumbent_validation_report->issues[1].observed_value == 8 &&
            failed.final_incumbent_validation_report->issues[1].limit_value == 1 &&
            failed.candidate_availability == CfgrCandidateAvailability::FinalValidationFailed &&
            failed.total_elapsed_ns == 51 && failed.final_validation_elapsed_ns == 6 &&
            failed.total_time_limit_reached &&
            failed.candidate_cache_create_calls == 1 && failed.candidate_cache_destroy_calls == 1 &&
            failed.candidate_cache_destroyed_entries == original.candidate_cache_destroyed_entries &&
            failed.route_candidate_evaluations == original.route_candidate_evaluations,
        "injected final failure preserves ordered report and clears incumbent metadata");

  for (const auto end : {std::uint64_t{149}, std::uint64_t{150}, std::uint64_t{151}}) {
    auto timed = original;
    timed.status = CfgrSearchStatus::SearchLimitReached;
    timed.final_incumbent_validation_calls = 0;
    std::size_t index = 0;
    const auto injected_clock = [&] { return index++ == 0 ? std::uint64_t{145} : end; };
    detail::finalize_cfgr_result(timed, input, 50, 100, injected_clock, validate_mapping);
    check(timed.status == CfgrSearchStatus::SearchLimitReached && timed.candidate.has_value() &&
              timed.final_incumbent_validation_passed && timed.total_elapsed_ns == end - 100 &&
              timed.total_time_limit_reached == (end >= 150) &&
              timed.candidate_availability == (end >= 150 ? CfgrCandidateAvailability::VerifiedAfterLimit
                                                          : CfgrCandidateAvailability::VerifiedWithinLimit),
          "final completion boundary distinguishes verified availability without changing search status");
  }
}

void test_finalization_without_candidate() {
  const auto input = cpu_dependency_fixture();
  CfgrMultiSearchResult result;
  result.status = CfgrSearchStatus::NoFeasibleCandidate;
  std::size_t clock_calls = 0;
  std::size_t validator_calls = 0;
  const auto clock = [&] { ++clock_calls; return std::uint64_t{150}; };
  const auto validator = [&](const MappingProblem&, const FunctionMapping&) {
    ++validator_calls;
    return MappingValidationReport{MappingValidationStatus::Feasible, {}};
  };
  detail::finalize_cfgr_result(result, input, 50, 100, clock, validator);
  check(result.status == CfgrSearchStatus::NoFeasibleCandidate &&
            result.candidate_availability == CfgrCandidateAvailability::NoCandidate &&
            result.final_incumbent_validation_calls == 0 &&
            !result.final_incumbent_validation_report.has_value() &&
            result.final_validation_elapsed_ns == 0 && result.total_elapsed_ns == 50 &&
            result.total_time_limit_reached && clock_calls == 1 && validator_calls == 0,
        "no-candidate finalization records total boundary without invoking validator");
}

void test_owned_input_and_overall_clock() {
  auto input = cpu_dependency_fixture();
  const auto original = input;
  CfgrMultiSearchLimits limits{64, 64, 64, 1, 50, {}};
  bool changed = false;
  limits.wall_clock_ns = [&] {
    if (!changed) { input.problem.nodes[1].cpu_capacity_microcores = 1; changed = true; }
    return std::uint64_t{0};
  };
  const std::vector<std::uint64_t> times{100, 100, 145, 151};
  std::size_t time_index = 0;
  limits.overall_clock_ns = [&] { return times[time_index++]; };
  limits.dependency_partial_validation_enabled = true;
  const auto result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  const auto replay = mapping_from_solver_indices(original, result.assignment_node_indices,
                                                   result.route_candidate_indices);
  check(changed && result.candidate.has_value() && result.final_incumbent_validation_passed &&
            replay.status == SolverCandidateStatus::Feasible &&
            result.total_elapsed_ns == 51 && result.final_validation_elapsed_ns == 6 &&
            result.total_time_limit_reached &&
            result.candidate_availability == CfgrCandidateAvailability::VerifiedAfterLimit,
        "optimized search finalizes owned input and classifies total completion after limit");
  input = original;
  changed = false;
  time_index = 0;
  const auto single = cfgr_conflict_graph_guided_multi_reallocation(input, {{1, 1, 1, 1, 1}}, limits);
  check(changed && single.candidate.has_value() && single.final_incumbent_validation_passed &&
            single.candidate_availability == CfgrCandidateAvailability::VerifiedAfterLimit,
        "single-pass optimized search finalizes its owned input after caller mutation");
}

void test_preparation_deadline_boundaries() {
  const auto input = fixture();
  const ScenarioAwareSearchStart seed{{0, 1, 2, 0, 1, 2}};
  for (const int arm : {0, 1, 2, 3, 4, 5, 6}) {
    for (const bool from_input : {false, true}) {
      for (const std::uint64_t preparation : {std::uint64_t{48}, std::uint64_t{50},
                                               std::uint64_t{51}}) {
        CfgrMultiSearchLimits limits{64, 64, 64, 1, 50, {}};
        limits.incremental_objective_enabled = arm == 1 || arm == 6;
        limits.input_validation_reuse_enabled = arm == 2 || arm == 6;
        limits.candidate_cache_capacity = arm == 3 || arm == 6 ? 64 : 0;
        limits.adaptive_partial_validation_enabled = arm == 4 || arm == 6;
        limits.dependency_partial_validation_enabled = arm == 5 || arm == 6;
        std::size_t search_calls = 0;
        const auto cutoff = from_input ? std::size_t{7} : std::size_t{4};
        limits.wall_clock_ns = [&] { return ++search_calls >= cutoff ? std::uint64_t{2} : std::uint64_t{0}; };
        const std::vector<std::uint64_t> times = preparation < 50
            ? std::vector<std::uint64_t>{100, 100 + preparation, 150, 151}
            : std::vector<std::uint64_t>{100, 100 + preparation, 101 + preparation};
        std::size_t overall_calls = 0;
        limits.overall_clock_ns = [&] {
          const auto index = std::min(overall_calls++, times.size() - 1);
          return times[index];
        };
        const auto result = from_input
            ? cfgr_conflict_graph_guided_multi_from_input(input, limits)
            : cfgr_conflict_graph_guided_multi_reallocation(input, seed, limits);
        check(result.pre_search_elapsed_ns == preparation,
              "pre-search telemetry captures charged setup duration");
        if (preparation < 50) {
          check(result.status == CfgrSearchStatus::SearchLimitReached &&
                    result.wall_time_limit_reached && result.route_candidate_evaluations == 1 &&
                    result.candidate.has_value() && result.final_incumbent_validation_passed &&
                    result.candidate_availability == CfgrCandidateAvailability::VerifiedAfterLimit &&
                    result.total_elapsed_ns == 51,
                "charged setup leaves only remaining search budget and preserves late verified incumbent");
        } else {
          check(result.status == CfgrSearchStatus::SearchLimitReached &&
                    result.wall_time_limit_reached && search_calls == 0 &&
                    result.solver_input_validation_calls == 0 &&
                    result.route_candidate_evaluations == 0 && !result.candidate.has_value() &&
                    result.final_incumbent_validation_calls == 0 &&
                    result.candidate_availability == CfgrCandidateAvailability::NoCandidate &&
                    result.total_time_limit_reached && result.total_elapsed_ns == preparation + 1,
                "setup at or after deadline starts no search or candidate validation");
        }
      }
    }
  }
}

void test_heterogeneous_cpu_dependency() {
  auto input = cpu_dependency_fixture();
  bool has_rounding = false;
  for (std::size_t function = 0; function < input.problem.functions.size(); ++function) {
    auto& spec = input.problem.functions[function];
    const auto period = std::uint64_t{900'001} + function * 1009;
    spec.periods.front().period_ns = period;
    spec.relative_deadline_ns = period;
    spec.cpu_costs[0].execution_ns_per_job = 100'001 + function * 7'123;
    spec.cpu_costs[1].execution_ns_per_job = 200'003 + function * 9'251;
    has_rounding = has_rounding ||
        (spec.cpu_costs[0].execution_ns_per_job * cpu_capacity_scale_microcores) % period != 0;
  }
  check(has_rounding, "heterogeneous CPU fixture exercises ceiling division");
  for (const auto capacity : {std::uint64_t{200'000}, std::uint64_t{2'000'000}}) {
    input.problem.nodes[0].cpu_capacity_microcores = capacity;
    input.problem.nodes[1].cpu_capacity_microcores = capacity;
    const detail::ValidatedSolverInputSnapshot snapshot(input);
    std::size_t compared = 0;
    for (std::size_t mask = 0; mask < 32; ++mask) {
      std::vector<std::size_t> anchor(5);
      for (std::size_t function = 0; function < anchor.size(); ++function)
        anchor[function] = (mask >> function) & 1U;
      const auto state = detail::CfgrCpuDependencyState::create(snapshot.input(), anchor, 64);
      if (!state.has_value()) continue;
      for (std::size_t function = 0; function < anchor.size(); ++function) {
        auto changed = anchor;
        changed[function] = 1 - changed[function];
        const auto full = mapping_from_solver_indices(input, changed, {});
        std::uint64_t full_calls = 0, dependency_calls = 0, verification_calls = 0;
        const auto partial = snapshot.candidate_with_cpu_dependency(
            changed, {}, nullptr, &*state, false, full_calls, dependency_calls, verification_calls);
        check(dependency_calls == 1 && same_candidate(full, partial),
              "heterogeneous rounded CPU dependency matches complete full candidate");
        ++compared;
      }
    }
    check(compared == 160, "heterogeneous CPU fixture exhausts each single-function move");
  }
  std::uint64_t exact_load = 0;
  for (const auto& spec : input.problem.functions) {
    const auto scaled = spec.cpu_costs[0].execution_ns_per_job * cpu_capacity_scale_microcores;
    const auto period = spec.periods.front().period_ns;
    exact_load += scaled / period + (scaled % period != 0 ? 1 : 0);
  }
  for (const bool exact : {false, true}) {
    input.problem.nodes[0].cpu_capacity_microcores = exact_load - (exact ? 0 : 1);
    const detail::ValidatedSolverInputSnapshot snapshot(input);
    const auto state = detail::CfgrCpuDependencyState::create(snapshot.input(), {1, 0, 0, 0, 0}, 64);
    check(state.has_value(), "capacity-boundary dependency state initializes");
    if (!state.has_value()) continue;
    std::uint64_t full_calls = 0, dependency_calls = 0, verification_calls = 0;
    const auto partial = snapshot.candidate_with_cpu_dependency(
        {0, 0, 0, 0, 0}, {}, nullptr, &*state, false,
        full_calls, dependency_calls, verification_calls);
    const auto full = mapping_from_solver_indices(input, {0, 0, 0, 0, 0}, {});
    check(same_candidate(full, partial) && dependency_calls == 1 &&
              full.status == (exact ? SolverCandidateStatus::Feasible : SolverCandidateStatus::Infeasible),
          "dependency preserves exact-capacity and one-unit-over boundary");
  }
  auto overflow = input;
  overflow.problem.functions[0].relative_deadline_ns = std::numeric_limits<std::uint64_t>::max();
  overflow.problem.functions[0].cpu_costs[0].execution_ns_per_job =
      std::numeric_limits<std::uint64_t>::max();
  check(!detail::CfgrCpuDependencyState::create(overflow, {0, 0, 0, 0, 0}, 64).has_value() &&
            validate_mapping_solver_input(overflow).status != MappingSolverInputStatus::Ready,
        "overflowing model cannot enter CPU dependency path");
}

void test_exact_fifo_and_reports() {
  auto input = fixture();
  input.problem.nodes[0].cpu_capacity_microcores = 100'000;
  input.problem.nodes[0].memory_capacity_bytes = 1;
  input.problem.links[3].bandwidth_bytes_per_second = 5'000;
  const std::vector<std::size_t> assignment{0, 1, 2, 0, 1, 2};
  const auto routes = independent_route_vectors(input, assignment);
  check(routes.size() == 2, "same assignment has two distinct route vectors");
  if (routes.size() != 2) return;
  const auto first = mapping_from_solver_indices(input, assignment, routes[0]);
  const auto second = mapping_from_solver_indices(input, assignment, routes[1]);
  const detail::ValidatedSolverInputSnapshot snapshot(input);
  const auto partial_first = snapshot.candidate(assignment, routes[0], nullptr, nullptr, false, true);
  const auto partial_second = snapshot.candidate(assignment, routes[1], nullptr, nullptr, false, true);
  check(same_candidate(first, partial_first) && same_candidate(second, partial_second),
        "partial validation rechecks distinct routes and ordered bandwidth issues");
  auto changed_routes = input;
  std::swap(changed_routes.route_candidates[0].candidates[0],
            changed_routes.route_candidates[0].candidates[1]);
  const detail::ValidatedSolverInputSnapshot changed_routes_snapshot(changed_routes);
  const auto changed_route_full = mapping_from_solver_indices(changed_routes, assignment, routes[0]);
  const auto changed_route_partial = changed_routes_snapshot.candidate(
      assignment, routes[0], nullptr, nullptr, false, true);
  check(same_candidate(changed_route_full, changed_route_partial) &&
            !same_candidate(first, changed_route_partial) &&
            same_candidate(first, snapshot.candidate(assignment, routes[0], nullptr, nullptr, false, true)),
        "route candidate changes require a new partial snapshot");
  auto changed_model = input;
  changed_model.problem.nodes[0].memory_capacity_bytes = 1'000'000;
  changed_model.problem.links[3].bandwidth_bytes_per_second = 1'000'000;
  const detail::ValidatedSolverInputSnapshot changed_snapshot(changed_model);
  const auto changed_full = mapping_from_solver_indices(changed_model, assignment, routes[1]);
  const auto changed_partial = changed_snapshot.candidate(assignment, routes[1], nullptr, nullptr,
                                                           false, true);
  check(same_candidate(changed_full, changed_partial) && !same_candidate(second, changed_partial) &&
            same_candidate(second, snapshot.candidate(assignment, routes[1], nullptr, nullptr, false, true)),
        "model changes require new partial snapshot while old snapshot stays isolated");
  detail::CfgrCandidateCache cache(2);
  const detail::CfgrCandidateKey key_a{assignment, routes[0]};
  const detail::CfgrCandidateKey key_b{assignment, routes[1]};
  const detail::CfgrCandidateKey key_c{{0, 1, 2, 1, 1, 2}, routes[0]};
  check(first.status == SolverCandidateStatus::Infeasible && first.validation.has_value() &&
            first.validation->issues.size() >= 2 &&
            second.status == SolverCandidateStatus::Infeasible && !same_candidate(first, second),
        "distinct route vectors yield distinguishable infeasible full reports");
  check(!cache.insert(key_a, first) && !cache.insert(key_b, second),
        "capacity-two cache admits two exact keys");
  const auto* hit_b = cache.find(key_b);
  const auto* hit_a = cache.find(key_a);
  check(hit_a != nullptr && hit_b != nullptr && same_candidate(*hit_a, first) &&
            same_candidate(*hit_b, second),
        "infeasible cache hits replay complete ordered reports and route-specific mappings");
  check(cache.insert(key_c, first) && cache.find(key_a) == nullptr &&
            cache.find(key_b) != nullptr && cache.find(key_c) != nullptr,
        "A B hit-A C evicts A under FIFO rather than B under LRU");
  check(cache.peak_entries() == 2 &&
            cache.peak_payload_indices() == 2 * (assignment.size() + routes[0].size()),
        "cache reports peak live key index elements for one of two key copies");
}

void test_all_arms_against_full_reference() {
  for (const bool constrained : {false, true}) {
    auto input = fixture();
    if (constrained) {
      input.problem.nodes[0].cpu_capacity_microcores = 100'000;
      input.problem.nodes[0].memory_capacity_bytes = 1;
    }
    CfgrMultiSearchLimits limits{64, 64, 64, 3, 1000, {}};
    limits.wall_clock_ns = [] { return std::uint64_t{0}; };
    limits.overall_clock_ns = [] { return std::uint64_t{0}; };
    limits.incremental_objective_enabled = false;
    const auto full = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    for (const bool incremental : {false, true}) {
      for (const bool reuse : {false, true}) {
        for (const std::size_t capacity : {std::size_t{0}, std::size_t{64}}) {
          for (const bool partial : {false, true}) {
            limits.incremental_objective_enabled = incremental;
            limits.input_validation_reuse_enabled = reuse;
            limits.candidate_cache_capacity = capacity;
            limits.adaptive_partial_validation_enabled = partial;
            const auto arm = cfgr_conflict_graph_guided_multi_from_input(input, limits);
            check(same_search(full, arm), "every arm equals one full-objective full-validation reference");
            if (partial) check(arm.partial_validation_calls > 0,
                               "partial arm executes restricted validation");
          }
        }
      }
    }
  }
}

void test_partial_estimator_and_fallback() {
  auto input = fixture();
  input.problem.nodes[0].cpu_capacity_microcores = 100'000;
  CfgrMultiSearchLimits limits{64, 64, 64, 3, 1000, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  const auto full = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  limits.adaptive_partial_validation_enabled = true;
  const auto partial = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(same_search(full, partial) && partial.partial_validation_calls > 0 &&
            partial.candidate_mapping_validation_calls < full.candidate_mapping_validation_calls &&
            partial.partial_validation_fallbacks == 0,
        "partial arm skips model phase on infeasible candidates without changing result");
  limits.maximum_route_candidate_evaluations = 1;
  const auto fallback = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  check(fallback.partial_validation_calls == 0 && fallback.partial_validation_fallbacks == 1 &&
            fallback.candidate_mapping_validation_calls == 1,
        "partial estimator falls back when route budget is too small");
  auto invalid = input;
  invalid.problem.functions.clear();
  const auto rejected = cfgr_conflict_graph_guided_multi_reallocation(invalid, {{}}, limits);
  check(rejected.status == CfgrSearchStatus::InvalidInput && rejected.partial_validation_calls == 0,
        "partial arm rejects invalid model before candidate work");
}

void test_snapshot_candidates() {
  auto input = fixture();
  input.problem.nodes[0].cpu_capacity_microcores = 100'000;
  input.problem.nodes[0].memory_capacity_bytes = 1;
  const detail::ValidatedSolverInputSnapshot snapshot(input);
  std::size_t compared = 0;
  for (const auto node_a : {std::size_t{0}, std::size_t{1}}) {
    for (const auto node_b : {std::size_t{1}, std::size_t{2}}) {
      for (const auto node_c : {std::size_t{2}, std::size_t{0}}) {
        const std::vector<std::size_t> assignment{0, 1, 2, node_a, node_b, node_c};
        for (const auto& routes : independent_route_vectors(input, assignment)) {
          const auto full = mapping_from_solver_indices(input, assignment, routes);
          const auto reused = snapshot.candidate(assignment, routes, nullptr);
          std::uint64_t partial_calls = 0;
          const auto partial = snapshot.candidate(assignment, routes, nullptr, nullptr,
                                                  false, true, &partial_calls);
          bool equal = full.status == reused.status && full.validation.has_value() &&
                       reused.validation.has_value() &&
                       full.validation->status == reused.validation->status &&
                       full.validation->issues.size() == reused.validation->issues.size();
          for (std::size_t index = 0; equal && index < full.validation->issues.size(); ++index) {
            const auto& left = full.validation->issues[index];
            const auto& right = reused.validation->issues[index];
            equal = left.code == right.code && left.subject_id == right.subject_id &&
                    left.scenario_id == right.scenario_id &&
                    left.observed_value == right.observed_value && left.limit_value == right.limit_value;
          }
          check(equal && same_candidate(full, reused) && full.objective.has_value() == reused.objective.has_value() &&
                    (!full.objective.has_value() || same_objective(*full.objective, *reused.objective)),
                "snapshot candidate matches complete ordered full validation");
          check(partial_calls == 1 && same_candidate(full, partial),
                "partial validator preserves complete ordered infeasible report");
          ++compared;
        }
      }
    }
  }
  check(compared == 12, "snapshot candidate comparison exhausts 12 finite combinations");
  const auto feasible_input = fixture();
  const detail::ValidatedSolverInputSnapshot feasible_snapshot(feasible_input);
  std::uint64_t physical_validations = 0;
  const auto invalid_indices = feasible_snapshot.candidate({}, {}, nullptr, &physical_validations);
  check(invalid_indices.status == SolverCandidateStatus::InvalidIndices && physical_validations == 0,
        "physical mapping-validation counter excludes invalid candidate indices");
  const std::vector<std::size_t> feasible_assignment{0, 1, 2, 0, 1, 2};
  const auto feasible_routes = independent_route_vectors(feasible_input, feasible_assignment).front();
  const auto feasible_full = mapping_from_solver_indices(feasible_input, feasible_assignment, feasible_routes);
  const auto feasible_reused = feasible_snapshot.candidate(feasible_assignment, feasible_routes, nullptr);
  std::uint64_t partial_count = 0;
  std::uint64_t verification_count = 0;
  const auto feasible_partial = feasible_snapshot.candidate(
      feasible_assignment, feasible_routes, nullptr, nullptr, false, true,
      &partial_count, &verification_count);
  check(partial_count == 1 && verification_count == 1 &&
            same_candidate(feasible_full, feasible_partial),
        "partial feasible candidate receives authoritative full verification");
  static_cast<void>(feasible_snapshot.candidate(feasible_assignment, feasible_routes, nullptr,
                                               &physical_validations));
  check(physical_validations == 1, "physical mapping-validation counter increments at validator entry");
  check(feasible_full.status == SolverCandidateStatus::Feasible &&
            feasible_reused.status == feasible_full.status &&
            same_objective(*feasible_full.objective, *feasible_reused.objective),
        "snapshot preserves the complete feasible objective");
  auto changed_input = feasible_input;
  changed_input.objective.traffic_weight = 2;
  const auto changed_full = mapping_from_solver_indices(changed_input, feasible_assignment, feasible_routes);
  auto foreign_state = detail::IncrementalObjectiveState::create(
      feasible_input, {feasible_assignment, feasible_routes, feasible_full});
  const detail::ValidatedSolverInputSnapshot changed_snapshot(changed_input);
  check(foreign_state.has_value(), "foreign incremental state initializes");
  if (!foreign_state.has_value()) return;
  const auto changed_reused = changed_snapshot.candidate(feasible_assignment, feasible_routes,
                                                          &*foreign_state);
  check(foreign_state.has_value() && changed_full.status == SolverCandidateStatus::Feasible &&
            same_objective(*changed_full.objective, *changed_reused.objective) &&
            !same_objective(*changed_full.objective, *feasible_full.objective),
        "snapshot rejects foreign incremental state when objective changes");
  input.objective.cpu_scale_ppm = 0;
  check(snapshot.candidate({}, {}, nullptr).status == SolverCandidateStatus::InvalidIndices &&
            mapping_from_solver_indices(input, {}, {}).status == SolverCandidateStatus::InvalidInput,
        "owned snapshot is isolated from later mutation and public API preserves precedence");
  const detail::ValidatedSolverInputSnapshot invalid_snapshot(input);
  check(invalid_snapshot.candidate({}, {}, nullptr).status == SolverCandidateStatus::InvalidInput,
        "snapshot preserves invalid-input precedence over invalid indices");
  check(invalid_snapshot.candidate({}, {}, nullptr, nullptr, false, true).status ==
            SolverCandidateStatus::InvalidInput,
        "partial mode rejects invalid input before candidate indices");
  input = fixture();
  input.problem.nodes[0].cpu_capacity_microcores = std::numeric_limits<std::uint64_t>::max();
  const detail::ValidatedSolverInputSnapshot numeric_snapshot(input);
  check(mapping_from_solver_indices(input, {}, {}).status == SolverCandidateStatus::UnsupportedNumericRange &&
            numeric_snapshot.candidate({}, {}, nullptr).status == SolverCandidateStatus::UnsupportedNumericRange,
        "snapshot preserves unsupported numeric precedence over invalid indices");
}

void test_seed_limit_replay() {
  const auto input = fixture();
  const ScenarioAwareSearchStart seed{{0, 1, 2, 0, 1, 2}};
  CfgrMultiSearchLimits limits{64, 64, 1, 3, 1000, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  const auto limited = cfgr_conflict_graph_guided_multi_reallocation(input, seed, limits);
  const auto replay = mapping_from_solver_indices(input, limited.assignment_node_indices,
                                                   limited.route_candidate_indices);
  check(limited.status == CfgrSearchStatus::SearchLimitReached && limited.candidate.has_value() &&
            replay.status == SolverCandidateStatus::Feasible &&
            same_objective(*limited.candidate->objective, *replay.objective),
        "seed route budget stop retains replayable candidate");
  std::uint64_t ticks = 0;
  limits.maximum_route_candidate_evaluations = 64;
  limits.maximum_wall_time_ns = 3;
  limits.wall_clock_ns = [&ticks] { return ticks++; };
  const auto expired = cfgr_conflict_graph_guided_multi_reallocation(input, seed, limits);
  const auto timed_replay = mapping_from_solver_indices(input, expired.assignment_node_indices,
                                                         expired.route_candidate_indices);
  check(expired.status == CfgrSearchStatus::SearchLimitReached && expired.candidate.has_value() &&
            expired.final_incumbent_validation_calls == 1 && expired.final_incumbent_validation_passed &&
            timed_replay.status == SolverCandidateStatus::Feasible &&
            same_objective(*expired.candidate->objective, *timed_replay.objective),
        "injected-clock seed stop retains replayable candidate");
}

void test_input_validation_reuse() {
  for (const auto budget : {std::uint64_t{1}, std::uint64_t{3}, std::uint64_t{64}}) {
    for (const bool incremental : {false, true}) {
      auto input = fixture();
      input.problem.nodes[0].cpu_capacity_microcores = 100'000;
      CfgrMultiSearchLimits limits{64, budget, budget, 3, 1'000'000, {}};
      limits.wall_clock_ns = [] { return std::uint64_t{0}; };
      limits.overall_clock_ns = [] { return std::uint64_t{0}; };
      limits.incremental_objective_enabled = incremental;
      const ScenarioAwareSearchStart seed{{0, 1, 2, 0, 1, 2}};
      const auto full = cfgr_conflict_graph_guided_multi_reallocation(input, seed, limits);
      limits.input_validation_reuse_enabled = true;
      const auto reused = cfgr_conflict_graph_guided_multi_reallocation(input, seed, limits);
      bool edges_equal = full.conflict_graph.size() == reused.conflict_graph.size();
      for (std::size_t index = 0; edges_equal && index < full.conflict_graph.size(); ++index) {
        const auto& left = full.conflict_graph[index];
        const auto& right = reused.conflict_graph[index];
        edges_equal = left.first_function_index == right.first_function_index &&
            left.second_function_index == right.second_function_index &&
            left.kind == right.kind && left.issue_code == right.issue_code &&
            left.resource_id == right.resource_id;
      }
      check(same_search(full, reused) && full.status == reused.status &&
                full.assignment_node_indices == reused.assignment_node_indices &&
                full.route_candidate_indices == reused.route_candidate_indices &&
                full.function_groups_examined == reused.function_groups_examined &&
                full.assignment_candidates_examined == reused.assignment_candidates_examined &&
                full.route_candidate_evaluations == reused.route_candidate_evaluations &&
                full.infeasible_candidates == reused.infeasible_candidates && edges_equal &&
                full.candidate.has_value() == reused.candidate.has_value() &&
                (!full.candidate.has_value() || same_objective(*full.candidate->objective,
                                                                 *reused.candidate->objective)) &&
                full.solver_input_validation_calls == 1 + full.route_candidate_evaluations &&
                reused.solver_input_validation_calls == 1 &&
                reused.solver_input_validation_reuses == reused.route_candidate_evaluations,
            "input reuse matches full CFGR on infeasible feedback and tight budgets");
    }
  }
  for (int invalid = 0; invalid < 3; ++invalid) {
    auto input = fixture();
    if (invalid == 0) input.problem.functions.clear();
    if (invalid == 1) input.objective.cpu_scale_ppm = 0;
    if (invalid == 2) input.route_candidates.clear();
    CfgrMultiSearchLimits limits{64, 64, 64, 3, 1'000'000, {}};
    limits.wall_clock_ns = [] { return std::uint64_t{0}; };
    limits.overall_clock_ns = [] { return std::uint64_t{0}; };
    const auto full = cfgr_conflict_graph_guided_multi_reallocation(input, {{}}, limits);
    limits.input_validation_reuse_enabled = true;
    const auto reused = cfgr_conflict_graph_guided_multi_reallocation(input, {{}}, limits);
    check(full.status == CfgrSearchStatus::InvalidInput && reused.status == full.status &&
              reused.solver_input_validation_calls == 1 &&
              reused.solver_input_validation_reuses == 0,
          "invalid input precedes invalid seed with reuse enabled");
  }
}

void test_candidate_cache_differential() {
  bool observed_hit = false;
  bool observed_eviction = false;
  bool observed_infeasible_with_hit = false;
  for (const bool incremental : {false, true}) {
    for (const auto budget : {std::uint64_t{1}, std::uint64_t{3}, std::uint64_t{64}}) {
      for (const bool constrained : {false, true}) {
        auto input = constrained ? fixture() : chained_fixture();
        if (constrained) input.problem.nodes[0].cpu_capacity_microcores = 100'000;
        CfgrMultiSearchLimits limits{64, budget, budget, constrained ? 3U : 1U, 60'000'000'000ULL, {}};
        limits.wall_clock_ns = [] { return std::uint64_t{0}; };
        limits.incremental_objective_enabled = incremental;
        const auto full = cfgr_conflict_graph_guided_multi_from_input(input, limits);
        check(full.candidate_cache_create_calls == 0 && full.candidate_cache_destroy_calls == 0 &&
                  full.candidate_cache_peak_key_index_payload_bytes == 0,
              "disabled cache has no lifecycle or key payload");
        for (const bool reuse : {false, true}) {
          for (const auto capacity : {std::size_t{1}, std::size_t{64}}) {
            limits.input_validation_reuse_enabled = reuse;
            limits.candidate_cache_capacity = capacity;
            const auto cached = cfgr_conflict_graph_guided_multi_from_input(input, limits);
            observed_hit = observed_hit || cached.candidate_cache_hits > 0;
            observed_eviction = observed_eviction || cached.candidate_cache_evictions > 0;
            observed_infeasible_with_hit = observed_infeasible_with_hit ||
                (cached.infeasible_candidates > 0 && cached.candidate_cache_hits > 0);
            check(same_search(full, cached) &&
                      cached.candidate_cache_hits + cached.candidate_cache_misses ==
                          cached.route_candidate_evaluations &&
                      cached.candidate_mapping_validation_calls == cached.candidate_cache_misses &&
                      cached.candidate_cache_peak_entries <= capacity &&
                      cached.candidate_cache_create_calls == 1 &&
                      cached.candidate_cache_destroy_calls == 1 &&
                      cached.total_elapsed_ns >= cached.candidate_cache_create_elapsed_ns &&
                      cached.total_elapsed_ns >= cached.candidate_cache_destroy_elapsed_ns &&
                      cached.candidate_cache_destroyed_entries ==
                          cached.candidate_cache_inserts - cached.candidate_cache_evictions &&
                      cached.candidate_cache_peak_key_index_payload_bytes ==
                          cached.candidate_cache_peak_key_index_elements * 2 * sizeof(std::size_t) &&
                      cached.candidate_cache_insert_elapsed_ns >=
                          cached.candidate_cache_insert_only_elapsed_ns +
                              cached.candidate_cache_eviction_elapsed_ns &&
                      cached.solver_input_validation_reuses ==
                          (reuse ? cached.candidate_cache_misses : 0),
                  "cache and input reuse preserve full bounded CFGR result");
          }
        }
      }
    }
  }
  auto infeasible_chained = chained_fixture();
  infeasible_chained.problem.nodes[0].cpu_capacity_microcores = 3'000'000;
  CfgrMultiSearchLimits feedback_limits{64, 64, 64, 1, 60'000'000'000ULL, {}};
  feedback_limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  const auto feedback_full = cfgr_conflict_graph_guided_multi_from_input(infeasible_chained,
                                                                        feedback_limits);
  feedback_limits.candidate_cache_capacity = 64;
  const auto feedback_cached = cfgr_conflict_graph_guided_multi_from_input(infeasible_chained,
                                                                          feedback_limits);
  observed_infeasible_with_hit = observed_infeasible_with_hit ||
      (feedback_cached.infeasible_candidates > 0 && feedback_cached.candidate_cache_hits > 0);
  check(same_search(feedback_full, feedback_cached),
        "cache preserves infeasible feedback across chained passes");
  auto changed = chained_fixture();
  changed.objective.cpu_weight = 2;
  const auto changed_cached = cfgr_conflict_graph_guided_multi_from_input(changed, feedback_limits);
  feedback_limits.candidate_cache_capacity = 0;
  const auto changed_full = cfgr_conflict_graph_guided_multi_from_input(changed, feedback_limits);
  check(same_search(changed_full, changed_cached) &&
            changed_cached.candidate.has_value() && feedback_cached.candidate.has_value() &&
            !same_objective(*changed_cached.candidate->objective, *feedback_cached.candidate->objective),
        "cache cannot reuse candidates across invocations with changed input");
  changed.objective.cpu_scale_ppm = 0;
  feedback_limits.candidate_cache_capacity = 64;
  feedback_limits.input_validation_reuse_enabled = true;
  const auto invalid = cfgr_conflict_graph_guided_multi_reallocation(changed, {{}}, feedback_limits);
  check(invalid.status == CfgrSearchStatus::InvalidInput && invalid.candidate_cache_hits == 0 &&
            invalid.candidate_cache_misses == 0 && invalid.candidate_cache_create_calls == 1 &&
            invalid.candidate_cache_destroy_calls == 1 && invalid.candidate_cache_destroyed_entries == 0,
        "invalid input precedes seed and cache lookup in combined mode");
  feedback_limits.maximum_wall_time_ns = 0;
  const auto expired = cfgr_conflict_graph_guided_multi_from_input(chained_fixture(), feedback_limits);
  check(expired.status == CfgrSearchStatus::SearchLimitReached &&
            expired.candidate_cache_create_calls == 0 && expired.candidate_cache_destroy_calls == 0 &&
            expired.candidate_cache_destroyed_entries == 0 && expired.candidate_cache_lookups == 0,
        "pre-search deadline prevents cache creation on immediate wall-limit return");
  check(observed_hit && observed_eviction, "cache differential exercises hits and FIFO evictions");
  check(observed_infeasible_with_hit, "cache differential exercises infeasible feedback and hits");
}

void test_cfgr_guidance_and_incremental_ablations() {
  const auto input = fixture();
  const ScenarioAwareSearchStart seed{{0, 1, 2, 0, 1, 2}};
  const CfgrMultiSearchLimits base_limits{64, 64, 64, 3, 60'000'000'000ULL, {}};
  auto structural_limits = base_limits;
  structural_limits.conflict_guidance = CfgrConflictGuidance::StructuralOnly;
  auto disabled_limits = base_limits;
  disabled_limits.conflict_guidance = CfgrConflictGuidance::Disabled;
  disabled_limits.incremental_objective_enabled = false;
  const auto structural = cfgr_conflict_graph_guided_multi_reallocation(
      input, seed, structural_limits);
  const auto disabled = cfgr_conflict_graph_guided_multi_reallocation(
      input, seed, disabled_limits);
  check(structural.status == CfgrSearchStatus::CandidateFound &&
            structural.conflict_graph.empty() &&
            !structural.structural_adjacency.empty() && disabled.status ==
                CfgrSearchStatus::CandidateFound &&
            disabled.conflict_graph.empty() && disabled.structural_adjacency.empty() &&
            disabled.candidate.has_value() && structural.candidate.has_value() &&
            same_objective(*disabled.candidate->objective,
                           *structural.candidate->objective),
        "CFGR structural-only and guidance-off ablations remain bounded and equivalent");
  const auto disabled_full = mapping_from_solver_indices(
      input, disabled.assignment_node_indices, disabled.route_candidate_indices);
  check(disabled_full.status == SolverCandidateStatus::Feasible &&
            same_objective(*disabled_full.objective, *disabled.candidate->objective),
        "CFGR no-incremental ablation retains full objective parity");

  auto validation_input = input;
  validation_input.problem.nodes[0].cpu_capacity_microcores = 100'000;
  auto validation_limits = base_limits;
  validation_limits.conflict_guidance = CfgrConflictGuidance::ValidationOnly;
  const auto validation = cfgr_conflict_graph_guided_multi_reallocation(
      validation_input, seed, validation_limits);
  auto combined_limits = base_limits;
  combined_limits.conflict_guidance = CfgrConflictGuidance::ValidationAndStructural;
  const auto combined = cfgr_conflict_graph_guided_multi_reallocation(
      validation_input, seed, combined_limits);
  bool typed_cpu_issue = false;
  for (const auto& edge : validation.conflict_graph) {
    if (edge.kind == CfgrConflictKind::ValidationIssue &&
        edge.issue_code == MappingIssueCode::CpuCapacityExceeded &&
        edge.resource_id == "n0") {
      typed_cpu_issue = true;
    }
  }
  check(!validation.conflict_graph.empty() && validation.structural_adjacency.empty() &&
            !combined.conflict_graph.empty() && !combined.structural_adjacency.empty() &&
            typed_cpu_issue,
        "CFGR validation-only and combined modes retain typed resource issues");
}
}

int main() {
  test_multi_move_matches_independent_exhaustive_optimum();
  test_infeasible_seed_and_boundaries();
  test_from_input_initialization_and_selected_route_link_incidence();
  test_from_input_chains_strict_improvements();
  test_from_input_initialization_timing();
  test_cfgr_guidance_and_incremental_ablations();
  test_input_validation_reuse();
  test_snapshot_candidates();
  test_seed_limit_replay();
  test_candidate_cache_differential();
  test_exact_fifo_and_reports();
  test_all_arms_against_full_reference();
  test_partial_estimator_and_fallback();
  test_cpu_dependency_exhaustive();
  test_dependency_search_and_final_verification();
  test_finalization_failure_and_timing();
  test_finalization_without_candidate();
  test_owned_input_and_overall_clock();
  test_preparation_deadline_boundaries();
  test_heterogeneous_cpu_dependency();
  return failures == 0 ? 0 : 1;
}
