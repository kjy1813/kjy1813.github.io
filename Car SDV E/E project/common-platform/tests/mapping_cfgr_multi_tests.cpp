#include "ee/mapping_solver.hpp"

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
  return failures == 0 ? 0 : 1;
}
