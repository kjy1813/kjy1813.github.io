#include "mapping_baseline_fixtures.hpp"

#include "ee/mapping.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_manual_candidate_preserves_validator_authority() {
  const auto feasible = zonalsdv::ee::manual_mapping_candidate(
      mapping_test::make_cost_problem(), mapping_test::make_cost_mapping());
  check(feasible.status == zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            feasible.mapping.has_value() && feasible.cost.has_value(),
        "manual baseline returns a feasible evaluated candidate");

  auto invalid = mapping_test::make_cost_mapping();
  invalid.assignments.pop_back();
  const auto rejected = zonalsdv::ee::manual_mapping_candidate(
      mapping_test::make_cost_problem(), invalid);
  check(rejected.status ==
                zonalsdv::ee::MappingCandidateStatus::InvalidManualCandidate &&
            !rejected.mapping.has_value(),
        "manual baseline exposes candidate rejection without a global claim");
}

void test_greedy_candidates_are_deterministic_and_distinct() {
  const auto problem = mapping_test::make_greedy_problem();
  const auto capacity_first =
      zonalsdv::ee::capacity_aware_greedy_mapping(problem, {10'000});
  const auto capacity_second =
      zonalsdv::ee::capacity_aware_greedy_mapping(problem, {10'000});
  check(capacity_first.status ==
                zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            capacity_first.mapping.has_value() &&
            capacity_second.mapping.has_value() &&
            mapping_test::same_mapping(*capacity_first.mapping,
                                       *capacity_second.mapping),
        "capacity-aware greedy is deterministic");
  if (capacity_first.mapping.has_value()) {
    check(capacity_first.mapping->assignments[0].node_id == "node-a" &&
              capacity_first.mapping->assignments[1].node_id == "node-b" &&
              capacity_first.mapping->routes[0].link_ids ==
                  std::vector<std::string>{"a-b"},
          "capacity-aware greedy balances CPU and uses canonical routing");
  }

  const auto communication_first =
      zonalsdv::ee::communication_aware_greedy_mapping(problem, {10'000});
  const auto communication_second =
      zonalsdv::ee::communication_aware_greedy_mapping(problem, {10'000});
  check(communication_first.status ==
                zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            communication_first.mapping.has_value() &&
            communication_second.mapping.has_value() &&
            mapping_test::same_mapping(*communication_first.mapping,
                                       *communication_second.mapping),
        "communication-aware greedy is deterministic");
  if (communication_first.mapping.has_value()) {
    check(communication_first.mapping->assignments[0].node_id == "node-a" &&
              communication_first.mapping->assignments[1].node_id == "node-a" &&
              communication_first.mapping->routes[0].link_ids.empty(),
          "communication-aware greedy avoids incremental routed traffic");
  }
}

void test_greedy_failure_is_not_global_infeasibility() {
  auto problem = mapping_test::make_greedy_problem();
  problem.functions[0].allowed_nodes = {"node-a"};
  problem.functions[0].cpu_costs = {{"nominal", "node-a", 200'000}};
  problem.functions[1].allowed_nodes = {"node-a"};
  problem.functions[1].cpu_costs = {{"nominal", "node-a", 200'000}};
  problem.relations = {{zonalsdv::ee::FunctionRelationKind::SeparateNode,
                        {"producer", "consumer"}}};
  const auto result =
      zonalsdv::ee::capacity_aware_greedy_mapping(problem, {10'000});
  check(result.status ==
                zonalsdv::ee::MappingCandidateStatus::HeuristicNoCandidateFound &&
            !result.mapping.has_value() && !result.assignment_space_complete,
        "greedy failure is only a heuristic no-candidate result");
}

void test_exhaustive_oracle_reports_enumeration_scope_and_caps() {
  const auto problem = mapping_test::make_greedy_problem();
  const auto complete =
      zonalsdv::ee::exhaustive_mapping_oracle(problem, {4, 4, 10'000});
  check(complete.status == zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            complete.mapping.has_value() && complete.cost.has_value() &&
            complete.assignment_combinations_evaluated == 4 &&
            complete.route_combinations_evaluated == 4 &&
            complete.assignment_space_complete && complete.routing_space_complete,
        "tiny oracle enumerates all allowed assignments and simple routes");

  const auto capped =
      zonalsdv::ee::exhaustive_mapping_oracle(problem, {2, 10, 10'000});
  check(capped.status ==
                zonalsdv::ee::MappingCandidateStatus::SearchLimitReached &&
            capped.assignment_combinations_evaluated == 2 &&
            !capped.assignment_space_complete,
        "assignment-capped oracle reports incomplete search");
}

void test_route_cap_preserves_completed_assignment_scope() {
  const auto result = zonalsdv::ee::exhaustive_mapping_oracle(
      mapping_test::make_alternate_route_problem(), {1, 1, 10'000});
  check(result.status ==
                zonalsdv::ee::MappingCandidateStatus::SearchLimitReached &&
            result.assignment_combinations_evaluated == 1 &&
            result.route_combinations_evaluated == 1 &&
            result.assignment_space_complete && !result.routing_space_complete,
        "route cap keeps a fully enumerated assignment space marked complete");
}

void test_exhaustive_oracle_enumerates_alternate_simple_routes() {
  const auto problem = mapping_test::make_alternate_route_problem();
  const auto greedy =
      zonalsdv::ee::capacity_aware_greedy_mapping(problem, {10'000});
  const auto exhaustive =
      zonalsdv::ee::exhaustive_mapping_oracle(problem, {1, 2, 10'000});
  check(greedy.status ==
                zonalsdv::ee::MappingCandidateStatus::HeuristicNoCandidateFound &&
            exhaustive.status ==
                zonalsdv::ee::MappingCandidateStatus::CandidateFound &&
            exhaustive.mapping.has_value() &&
            exhaustive.route_combinations_evaluated == 2 &&
            exhaustive.assignment_space_complete &&
            exhaustive.routing_space_complete,
        "exhaustive oracle finds a feasible alternate route missed by greedy");
  if (exhaustive.mapping.has_value()) {
    check(exhaustive.mapping->routes[0].link_ids ==
              std::vector<std::string>{"via-c-1", "via-c-2"},
          "alternate route follows deterministic directed link order");
  }
}

void test_exhaustive_oracle_proves_only_complete_infeasibility() {
  auto problem = mapping_test::make_greedy_problem();
  problem.functions[0].allowed_nodes = {"node-a"};
  problem.functions[0].cpu_costs = {{"nominal", "node-a", 200'000}};
  problem.functions[1].allowed_nodes = {"node-a"};
  problem.functions[1].cpu_costs = {{"nominal", "node-a", 200'000}};
  problem.relations = {{zonalsdv::ee::FunctionRelationKind::SeparateNode,
                        {"producer", "consumer"}}};
  const auto proof =
      zonalsdv::ee::exhaustive_mapping_oracle(problem, {1, 1, 10'000});
  check(proof.status ==
                zonalsdv::ee::MappingCandidateStatus::ExhaustiveNoFeasibleMapping &&
            proof.assignment_combinations_evaluated == 1 &&
            proof.route_combinations_evaluated == 1 &&
            proof.assignment_space_complete && proof.routing_space_complete,
        "global infeasibility requires complete assignment and route spaces");
}

void test_shared_eight_function_architecture_fixtures() {
  const std::vector<zonalsdv::ee::MappingProblem> architectures = {
      mapping_test::make_shared_eight_function_problem("distributed", 8, false),
      mapping_test::make_shared_eight_function_problem("domain", 4, false),
      mapping_test::make_shared_eight_function_problem("zonal", 4, true),
  };
  for (const auto& problem : architectures) {
    const auto capacity =
        zonalsdv::ee::capacity_aware_greedy_mapping(problem, {100'000});
    const auto communication =
        zonalsdv::ee::communication_aware_greedy_mapping(problem, {100'000});
    check(problem.functions.size() == 8 && problem.edges.size() == 7 &&
              capacity.mapping.has_value() && communication.mapping.has_value() &&
              zonalsdv::ee::validate_mapping(problem, *capacity.mapping).feasible() &&
              zonalsdv::ee::validate_mapping(problem,
                                             *communication.mapping).feasible(),
          "shared eight-function architecture fixture yields feasible baselines");
  }
  check(architectures[0].functions[3].id == architectures[1].functions[3].id &&
            architectures[1].functions[3].id ==
                architectures[2].functions[3].id,
        "architecture fixtures share logical function IDs");
}

}

int main() {
  test_manual_candidate_preserves_validator_authority();
  test_greedy_candidates_are_deterministic_and_distinct();
  test_greedy_failure_is_not_global_infeasibility();
  test_exhaustive_oracle_reports_enumeration_scope_and_caps();
  test_route_cap_preserves_completed_assignment_scope();
  test_exhaustive_oracle_enumerates_alternate_simple_routes();
  test_exhaustive_oracle_proves_only_complete_infeasibility();
  test_shared_eight_function_architecture_fixtures();
  return failures == 0 ? 0 : 1;
}
