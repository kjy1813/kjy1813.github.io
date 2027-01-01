#include "cfgr_finite_oracle.hpp"
#include "mapping_solver_cfgr_cache.hpp"
#include "mapping_solver_cfgr_cpu_dependency.hpp"
#include "mapping_solver_incremental_objective.hpp"
#include "mapping_solver_internal.hpp"
#include "mapping_solver_search_internal.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace zonalsdv::ee;

bool same_objective(const MappingSolverObjectiveValue& first, const MappingSolverObjectiveValue& second) {
  return first.numerator == second.numerator && first.denominator == second.denominator &&
         first.scenario_peak_cpu_ppm == second.scenario_peak_cpu_ppm &&
         first.scenario_routed_traffic_bytes_per_second == second.scenario_routed_traffic_bytes_per_second;
}

bool same_candidate(const SolverCandidateResult& first, const SolverCandidateResult& second) {
  if (first.status != second.status || first.mapping.has_value() != second.mapping.has_value() ||
      first.validation.has_value() != second.validation.has_value() ||
      first.objective.has_value() != second.objective.has_value()) return false;
  if (first.mapping.has_value()) {
    if (first.mapping->assignments.size() != second.mapping->assignments.size() ||
        first.mapping->routes.size() != second.mapping->routes.size()) return false;
    for (std::size_t index = 0; index < first.mapping->assignments.size(); ++index)
      if (first.mapping->assignments[index].function_id != second.mapping->assignments[index].function_id ||
          first.mapping->assignments[index].node_id != second.mapping->assignments[index].node_id) return false;
    for (std::size_t index = 0; index < first.mapping->routes.size(); ++index)
      if (first.mapping->routes[index].edge_id != second.mapping->routes[index].edge_id ||
          first.mapping->routes[index].link_ids != second.mapping->routes[index].link_ids) return false;
  }
  if (first.validation.has_value()) {
    if (first.validation->status != second.validation->status ||
        first.validation->issues.size() != second.validation->issues.size()) return false;
    for (std::size_t index = 0; index < first.validation->issues.size(); ++index) {
      const auto& left = first.validation->issues[index];
      const auto& right = second.validation->issues[index];
      if (left.code != right.code || left.subject_id != right.subject_id ||
          left.scenario_id != right.scenario_id || left.observed_value != right.observed_value ||
          left.limit_value != right.limit_value) return false;
    }
  }
  return !first.objective.has_value() || same_objective(*first.objective, *second.objective);
}

struct Totals {
  std::uint64_t cases{}, invalid{}, infeasible{}, feasible{}, comparisons{}, cache_hits{};
  std::uint64_t dependency_checks{}, dependency_fallbacks{}, multi_issue_cases{}, order_witnesses{}, search_arms{}, failures{};
  std::uint64_t candidate_model_checks{}, candidate_incremental_witnesses{};
  std::uint64_t search_reuse_active{}, search_cache_enabled{}, search_cache_hit_arms{}, search_cache_miss_only_arms{};
  std::uint64_t search_model_active{}, search_model_fallback{}, search_model_shadowed{};
  std::uint64_t search_dependency_active{}, search_dependency_fallback{};
  std::optional<MappingSolverObjectiveValue> best;
};

void require(const bool condition, Totals& totals, const std::string& label) {
  if (!condition) { ++totals.failures; std::cerr << "FAIL " << label << '\n'; }
}

std::vector<std::size_t> assignment_for(std::size_t mask, const std::size_t count,
                                        const std::size_t nodes) {
  std::vector<std::size_t> assignment(count);
  for (std::size_t index = 0; index < count; ++index) {
    assignment[index] = mask % nodes;
    mask /= nodes;
  }
  return assignment;
}

std::optional<detail::SearchCandidate> feasible_anchor(const MappingSolverInput& input, bool routed) {
  const auto combinations = routed ? std::size_t{27} : std::size_t{32};
  for (std::size_t mask = 0; mask < combinations; ++mask) {
    const auto assignment = assignment_for(mask, input.problem.functions.size(), routed ? 3 : 2);
    for (std::size_t route = 0; route < (routed ? 6U : 1U); ++route) {
      const auto routes = routed ? std::vector<std::size_t>{route} : std::vector<std::size_t>{};
      const auto expected = cfgr_finite::oracle(input, assignment, routes);
      if (expected.status != SolverCandidateStatus::Feasible) continue;
      const auto candidate = mapping_from_solver_indices(input, assignment, routes);
      if (same_candidate(expected, candidate)) return detail::SearchCandidate{assignment, routes, candidate};
    }
  }
  return std::nullopt;
}

void compare_case(const MappingSolverInput& input, const bool routed,
                  const std::vector<std::size_t>& assignment,
                  const std::vector<std::size_t>& routes,
                  detail::ValidatedSolverInputSnapshot& snapshot,
                  detail::IncrementalObjectiveState& objective,
                  detail::CfgrCandidateCache& ordinary_cache,
                  detail::CfgrCandidateCache& combined_cache, Totals& totals) {
  ++totals.cases;
  const auto expected = cfgr_finite::oracle(input, assignment, routes);
  const auto full = mapping_from_solver_indices(input, assignment, routes);
  if (expected.status == SolverCandidateStatus::InvalidIndices) ++totals.invalid;
  else if (expected.status == SolverCandidateStatus::Infeasible) ++totals.infeasible;
  else if (expected.status == SolverCandidateStatus::Feasible) {
    ++totals.feasible;
    if (!totals.best.has_value() || expected.objective->numerator < totals.best->numerator)
      totals.best = expected.objective;
  }
  if (expected.validation.has_value() && expected.validation->issues.size() >= 2) {
    ++totals.multi_issue_cases;
    if (expected.validation->issues[0].code != expected.validation->issues[1].code ||
        expected.validation->issues[0].subject_id != expected.validation->issues[1].subject_id ||
        expected.validation->issues[0].scenario_id != expected.validation->issues[1].scenario_id)
      ++totals.order_witnesses;
  }
  const auto label = std::string(routed ? "route" : "cpu") + " case=" + std::to_string(totals.cases);
  require(same_candidate(expected, full), totals, label + " independent arithmetic versus full");
  SolverCandidateResult dependency_result;
  for (std::size_t changed = 0; changed < (routed ? 1U : assignment.size()); ++changed) {
    auto anchor = assignment;
    anchor[changed] = anchor[changed] == 0 ? 1 : 0;
    const auto dependency = detail::CfgrCpuDependencyState::create(snapshot.input(), anchor, 1000);
    require(dependency.has_value() != routed, totals, label + " dependency support boundary");
    std::uint64_t full_calls = 0, partial_calls = 0, final_calls = 0;
    auto result = snapshot.candidate_with_cpu_dependency(
        assignment, routes, &objective, dependency.has_value() ? &*dependency : nullptr,
        true, full_calls, partial_calls, final_calls);
    totals.dependency_checks += partial_calls;
    if (partial_calls == 0) ++totals.dependency_fallbacks;
    ++totals.comparisons;
    require(same_candidate(full, result), totals, label + " dependency transition");
    if (changed == 0) dependency_result = std::move(result);
  }
  std::uint64_t candidate_model_checks = 0;
  const std::vector<SolverCandidateResult> arms{
      snapshot.candidate(assignment, routes, nullptr),
      snapshot.candidate(assignment, routes, nullptr, nullptr, true, true, &candidate_model_checks),
      snapshot.candidate(assignment, routes, &objective),
      snapshot.candidate(assignment, routes, &objective, nullptr, true, true, &candidate_model_checks)};
  totals.candidate_model_checks += candidate_model_checks;
  require(candidate_model_checks == (expected.status == SolverCandidateStatus::InvalidIndices ? 0U : 2U),
          totals, label + " candidate model-phase activation");
  for (const auto& arm : arms) {
    ++totals.comparisons;
    require(same_candidate(full, arm), totals, label + " candidate arm");
  }
  const detail::CfgrCandidateKey key{assignment, routes};
  require(ordinary_cache.find(key) == nullptr && combined_cache.find(key) == nullptr,
          totals, label + " unique complete key");
  ordinary_cache.insert(key, mapping_from_solver_indices(input, assignment, routes));
  combined_cache.insert(key, dependency_result);
  const auto* ordinary_hit = ordinary_cache.find(key);
  const auto* combined_hit = combined_cache.find(key);
  require(ordinary_hit != nullptr && same_candidate(full, *ordinary_hit), totals, label + " ordinary cache hit");
  require(combined_hit != nullptr && same_candidate(full, *combined_hit), totals, label + " combined cache hit");
  totals.comparisons += 2;
  totals.cache_hits += (ordinary_hit != nullptr ? 1 : 0) + (combined_hit != nullptr ? 1 : 0);
}

void compare_searches(const MappingSolverInput& input, Totals& totals) {
  CfgrMultiSearchLimits limits{100'000, 100'000, 100'000, input.problem.functions.size(), 1'000'000, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  limits.incremental_objective_enabled = false;
  const auto baseline = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  require(baseline.status == CfgrSearchStatus::CandidateFound && baseline.candidate.has_value() &&
              baseline.candidate_availability == CfgrCandidateAvailability::VerifiedWithinLimit &&
              totals.best.has_value() &&
              same_objective(*baseline.candidate->objective, *totals.best),
          totals, "full search reaches independent finite optimum");
  if (!baseline.candidate.has_value()) return;
  for (const bool incremental : {false, true}) for (const bool reuse : {false, true})
    for (const bool cache : {false, true}) for (const bool model_partial : {false, true})
      for (const bool dependency : {false, true}) {
        limits.incremental_objective_enabled = incremental;
        limits.input_validation_reuse_enabled = reuse;
        limits.candidate_cache_capacity = cache ? 128 : 0;
        limits.adaptive_partial_validation_enabled = model_partial;
        limits.dependency_partial_validation_enabled = dependency;
        const auto result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
        ++totals.search_arms;
        if (reuse && result.solver_input_validation_reuses > 0) ++totals.search_reuse_active;
        require(reuse ? result.solver_input_validation_reuses > 0
                      : result.solver_input_validation_reuses == 0,
                totals, "search input-reuse activation");
        require(result.status == baseline.status && result.candidate.has_value() &&
                    same_candidate(*result.candidate, *baseline.candidate) &&
                    result.assignment_node_indices == baseline.assignment_node_indices &&
                    result.route_candidate_indices == baseline.route_candidate_indices &&
                    result.route_candidate_evaluations == baseline.route_candidate_evaluations &&
                    result.assignment_candidates_examined == baseline.assignment_candidates_examined &&
                    result.function_groups_examined == baseline.function_groups_examined &&
                    result.route_candidate_evaluations <= limits.maximum_route_candidate_evaluations &&
                    result.final_incumbent_validation_calls == 1 && result.final_incumbent_validation_passed,
                totals, "search arm objective, keys, logical work and final verification");
        if (cache) {
          ++totals.search_cache_enabled;
          if (result.candidate_cache_hits > 0) ++totals.search_cache_hit_arms;
          else ++totals.search_cache_miss_only_arms;
          require(result.candidate_cache_lookups == result.route_candidate_evaluations &&
                                result.candidate_cache_hits + result.candidate_cache_misses ==
                                    result.route_candidate_evaluations,
                           totals, "search cache hits and misses retain logical budget accounting");
        }
        if (model_partial && dependency) {
          ++totals.search_model_shadowed;
          require(result.partial_validation_calls == 0, totals, "dependency precedence shadows model phase arm");
        } else if (model_partial) {
          if (result.partial_validation_calls > 0) ++totals.search_model_active;
          if (result.partial_validation_fallbacks > 0) ++totals.search_model_fallback;
          require(input.problem.edges.empty() ? result.partial_validation_calls == 0 &&
                                                  result.partial_validation_fallbacks > 0
                                            : result.partial_validation_calls > 0,
                  totals, "model phase activation or estimator fallback");
        }
        if (dependency) {
          if (result.dependency_partial_validation_calls > 0) ++totals.search_dependency_active;
          if (result.dependency_partial_fallbacks > 0) ++totals.search_dependency_fallback;
          require(input.problem.edges.empty()
                                    ? result.dependency_partial_validation_calls > 0
                                    : result.dependency_partial_validation_calls == 0 &&
                                          result.dependency_partial_fallbacks > 0,
                                totals, "search dependency activation or route fallback");
        }
        if (result.candidate.has_value()) {
          const auto final_full = mapping_from_solver_indices(input, result.assignment_node_indices,
                                                               result.route_candidate_indices);
          require(same_candidate(final_full, *result.candidate), totals, "final candidate fresh full replay");
        }
      }
  limits.maximum_route_candidate_evaluations = 1;
  const auto bounded = cfgr_conflict_graph_guided_multi_from_input(input, limits);
  require(bounded.status == CfgrSearchStatus::SearchLimitReached &&
              bounded.route_candidate_evaluations == 1 &&
              (!bounded.candidate.has_value() || (bounded.final_incumbent_validation_calls == 1 &&
                                                   bounded.final_incumbent_validation_passed)),
          totals, "tight budget and final verification");
}

Totals run_fixture(const bool routed, const SolverObjectiveKind kind) {
  Totals totals;
  const auto input = cfgr_finite::fixture(routed, kind);
  require(validate_mapping_solver_input(input).status == MappingSolverInputStatus::Ready,
          totals, "fixture input validation");
  detail::ValidatedSolverInputSnapshot snapshot(input);
  const auto anchor = feasible_anchor(snapshot.input(), routed);
  require(anchor.has_value(), totals, "independent feasible anchor");
  if (!anchor.has_value()) return totals;
  auto objective = detail::IncrementalObjectiveState::create(snapshot.input(), *anchor);
  require(objective.has_value(), totals, "incremental objective initialization");
  if (!objective.has_value()) return totals;
  objective->fail_next_refresh_for_test();
  const auto injected = snapshot.candidate(anchor->assignments, anchor->routes, &*objective);
  const auto recovered = snapshot.candidate(anchor->assignments, anchor->routes, &*objective);
  if (injected.status == SolverCandidateStatus::UnsupportedNumericRange &&
      same_candidate(anchor->candidate, recovered)) ++totals.candidate_incremental_witnesses;
  require(totals.candidate_incremental_witnesses == 1, totals,
          "candidate incremental objective executes and recovers after injected refresh failure");
  detail::CfgrCandidateCache ordinary_cache(256), combined_cache(256);
  const auto combinations = routed ? std::size_t{27} : std::size_t{32};
  for (std::size_t mask = 0; mask < combinations; ++mask) {
    const auto assignment = assignment_for(mask, input.problem.functions.size(), routed ? 3 : 2);
    for (std::size_t route = 0; route < (routed ? 6U : 1U); ++route)
      compare_case(input, routed, assignment, routed ? std::vector<std::size_t>{route}
                                                      : std::vector<std::size_t>{},
                   snapshot, *objective, ordinary_cache, combined_cache, totals);
  }
  require(totals.cases == (routed ? 162U : 32U), totals, "complete enumeration count");
  require(totals.invalid == (routed ? 144U : 0U), totals, "invalid route vector count");
  require(totals.feasible > 0 && totals.infeasible > 0 && (!routed || totals.order_witnesses > 0) &&
              totals.comparisons == (routed ? 7 : 11) * totals.cases &&
              totals.cache_hits == 2 * totals.cases &&
              totals.candidate_model_checks == 2 * (totals.feasible + totals.infeasible) &&
              (routed ? totals.dependency_checks == 0 && totals.dependency_fallbacks == totals.cases
                      : totals.dependency_checks == 5 * totals.cases && totals.dependency_fallbacks == 0),
          totals, "candidate arm activation and counts");
  compare_searches(input, totals);
  require(totals.search_arms == 32 && totals.search_reuse_active == 16 &&
              totals.search_cache_enabled == 16 && totals.search_cache_hit_arms == 16 &&
              totals.search_cache_hit_arms + totals.search_cache_miss_only_arms == 16 &&
              totals.search_model_shadowed == 8 &&
              (routed ? totals.search_model_active == 8 && totals.search_model_fallback == 0 &&
                            totals.search_dependency_active == 0 && totals.search_dependency_fallback == 16
                      : totals.search_model_active == 0 && totals.search_model_fallback == 8 &&
                            totals.search_dependency_active == 16),
          totals, "search control activation witnesses and legitimate fallbacks");
  return totals;
}
}

int main() {
  std::uint64_t failures = 0;
  for (const bool routed : {false, true}) for (const auto objective : {
      SolverObjectiveKind::NominalWeightedMean, SolverObjectiveKind::RobustWorst}) {
    const auto totals = run_fixture(routed, objective);
    failures += totals.failures;
    std::cout << (routed ? "route" : "cpu") << ' '
              << (objective == SolverObjectiveKind::NominalWeightedMean ? "nominal" : "robust")
              << " cases=" << totals.cases << " invalid=" << totals.invalid
              << " infeasible=" << totals.infeasible << " feasible=" << totals.feasible
              << " arm_comparisons=" << totals.comparisons << " cache_hits=" << totals.cache_hits
              << " dependency_checks=" << totals.dependency_checks
              << " dependency_fallbacks=" << totals.dependency_fallbacks
              << " multi_issue_cases=" << totals.multi_issue_cases
              << " order_witnesses=" << totals.order_witnesses
              << " candidate_model_checks=" << totals.candidate_model_checks
              << " candidate_incremental_witnesses=" << totals.candidate_incremental_witnesses
              << " search_reuse_active=" << totals.search_reuse_active
              << " search_cache_enabled=" << totals.search_cache_enabled
              << " search_cache_hit_arms=" << totals.search_cache_hit_arms
              << " search_cache_miss_only_arms=" << totals.search_cache_miss_only_arms
              << " search_model_active=" << totals.search_model_active
              << " search_model_fallback=" << totals.search_model_fallback
              << " search_model_shadowed=" << totals.search_model_shadowed
              << " search_dependency_active=" << totals.search_dependency_active
              << " search_dependency_fallback=" << totals.search_dependency_fallback
              << " search_incremental=unobservable"
              << " best_numerator=" << (totals.best.has_value() ? totals.best->numerator : 0)
              << " best_denominator=" << (totals.best.has_value() ? totals.best->denominator : 0)
              << " search_arms=" << totals.search_arms << " mismatches=" << totals.failures << '\n';
  }
  return failures == 0 ? 0 : 1;
}
