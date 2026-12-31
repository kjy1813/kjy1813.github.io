#include "cfgr_study_fingerprint.hpp"
#include "cfgr_study_oracle.hpp"
#include "mapping_solver_cfgr_cache.hpp"
#include "mapping_solver_cfgr_cpu_dependency.hpp"
#include "mapping_solver_fixture.hpp"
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
using namespace zonalsdv::ee::solver_fixture;
struct Candidate { std::vector<std::size_t> assignment, routes; };
struct Counts {
  std::uint64_t samples{}, feasible{}, infeasible{}, invalid{}, arm_checks{}, cache_hits{};
  std::uint64_t dependency_calls{}, dependency_fallbacks{}, model_calls{}, search_verified{}, failures{};
  std::optional<MappingSolverObjectiveValue> best;
};

void check(bool condition, Counts& counts, const std::string& message) {
  if (!condition) { ++counts.failures; std::cerr << "FAIL " << message << '\n'; }
}

bool same_objective(const MappingSolverObjectiveValue& left, const MappingSolverObjectiveValue& right) {
  return left.numerator == right.numerator && left.denominator == right.denominator &&
      left.scenario_peak_cpu_ppm == right.scenario_peak_cpu_ppm &&
      left.scenario_routed_traffic_bytes_per_second == right.scenario_routed_traffic_bytes_per_second;
}

bool same_candidate(const SolverCandidateResult& left, const SolverCandidateResult& right) {
  if (left.status != right.status || left.mapping.has_value() != right.mapping.has_value() ||
      left.validation.has_value() != right.validation.has_value() ||
      left.objective.has_value() != right.objective.has_value()) return false;
  if (left.mapping.has_value()) {
    if (left.mapping->assignments.size() != right.mapping->assignments.size() ||
        left.mapping->routes.size() != right.mapping->routes.size()) return false;
    for (std::size_t index = 0; index < left.mapping->assignments.size(); ++index)
      if (left.mapping->assignments[index].function_id != right.mapping->assignments[index].function_id ||
          left.mapping->assignments[index].node_id != right.mapping->assignments[index].node_id) return false;
    for (std::size_t index = 0; index < left.mapping->routes.size(); ++index)
      if (left.mapping->routes[index].edge_id != right.mapping->routes[index].edge_id ||
          left.mapping->routes[index].link_ids != right.mapping->routes[index].link_ids) return false;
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

std::optional<Candidate> select_candidate(const MappingSolverInput& input,
                                          const std::vector<std::size_t>& choices) {
  Candidate candidate;
  for (std::size_t function = 0; function < choices.size(); ++function) {
    if (choices[function] >= input.problem.functions[function].allowed_nodes.size()) return std::nullopt;
    const auto node = cfgr_study::index_of(input.problem.nodes,
        input.problem.functions[function].allowed_nodes[choices[function]]);
    if (node == input.problem.nodes.size()) return std::nullopt;
    candidate.assignment.push_back(node);
  }
  for (std::size_t edge = 0; edge < input.problem.edges.size(); ++edge) {
    const auto& spec = input.problem.edges[edge];
    const auto source = cfgr_study::index_of(input.problem.functions, spec.source_function_id);
    const auto destination = cfgr_study::index_of(input.problem.functions, spec.destination_function_id);
    if (source == input.problem.functions.size() || destination == input.problem.functions.size()) return std::nullopt;
    const auto& paths = input.route_candidates[edge].candidates;
    std::size_t route = 0;
    while (route < paths.size() && (paths[route].source_node_index != candidate.assignment[source] ||
                                     paths[route].destination_node_index != candidate.assignment[destination])) ++route;
    if (route == paths.size()) return std::nullopt;
    candidate.routes.push_back(route);
  }
  return candidate;
}

std::vector<Candidate> candidates(const MappingSolverInput& input, const bool cpu, Counts& counts) {
  std::vector<Candidate> output;
  const auto count = input.problem.functions.size();
  if (cpu) {
    for (std::size_t mask = 0; mask < 32; ++mask) {
      std::vector<std::size_t> options(count);
      for (std::size_t index = 0; index < count; ++index) options[index] = (mask >> index) & 1U;
      const auto candidate = select_candidate(input, options);
      if (!candidate.has_value()) { ++counts.failures; return output; }
      output.push_back(*candidate);
    }
    return output;
  }
  std::vector<std::vector<std::size_t>> options(3, std::vector<std::size_t>(count));
  for (std::size_t index = 0; index < count; ++index) { options[1][index] = 2; options[2][index] = index % 2; }
  for (std::size_t function = 0; function < count; ++function)
    for (const std::size_t alternative : {std::size_t{1}, std::size_t{2}}) {
      auto changed = options[0]; changed[function] = alternative; options.push_back(std::move(changed));
    }
  for (const auto& choice : options) {
    const auto candidate = select_candidate(input, choice);
    if (!candidate.has_value()) { ++counts.failures; return output; }
    output.push_back(*candidate);
  }
  auto invalid = output.front();
  invalid.routes[0] = (invalid.routes[0] + 1) % input.route_candidates[0].candidates.size();
  output.push_back(std::move(invalid));
  return output;
}

void verify_candidate_arms(const MappingSolverInput& input, const bool cpu,
                           const std::vector<Candidate>& samples, Counts& counts) {
  detail::ValidatedSolverInputSnapshot snapshot(input);
  std::optional<detail::SearchCandidate> anchor;
  for (const auto& sample : samples) {
    const auto expected = cfgr_study::oracle(input, sample.assignment, sample.routes);
    if (!expected.has_value() || expected->status != SolverCandidateStatus::Feasible) continue;
    const auto full = mapping_from_solver_indices(input, sample.assignment, sample.routes);
    if (same_candidate(*expected, full)) { anchor = detail::SearchCandidate{sample.assignment, sample.routes, full}; break; }
  }
  check(anchor.has_value(), counts, "independent feasible anchor");
  if (!anchor.has_value()) return;
  auto objective = detail::IncrementalObjectiveState::create(snapshot.input(), *anchor);
  check(objective.has_value(), counts, "incremental objective anchor");
  if (!objective.has_value()) return;
  detail::CfgrCandidateCache full_cache(256), reuse_cache(256), combined_cache(256);
  for (std::size_t index = 0; index < samples.size(); ++index) {
    const auto& sample = samples[index];
    ++counts.samples;
    const auto expected = cfgr_study::oracle(input, sample.assignment, sample.routes);
    if (!expected.has_value()) { check(false, counts, "unsupported oracle domain"); continue; }
    const auto full = mapping_from_solver_indices(input, sample.assignment, sample.routes);
    check(same_candidate(*expected, full), counts, "independent candidate " + std::to_string(index));
    if (expected->status == SolverCandidateStatus::Feasible) {
      ++counts.feasible;
      if (!counts.best.has_value() || expected->objective->numerator < counts.best->numerator)
        counts.best = expected->objective;
    } else if (expected->status == SolverCandidateStatus::Infeasible) ++counts.infeasible;
    else if (expected->status == SolverCandidateStatus::InvalidIndices) ++counts.invalid;
    auto changed_anchor = sample.assignment;
    if (cpu) changed_anchor[0] = 1 - changed_anchor[0];
    const auto dependency = detail::CfgrCpuDependencyState::create(snapshot.input(), changed_anchor, 1000);
    check(dependency.has_value() == cpu, counts, "dependency domain boundary");
    std::uint64_t physical = 0, dep_calls = 0, verification = 0, model_calls = 0;
    const auto incremental = snapshot.candidate(sample.assignment, sample.routes, &*objective, nullptr, false);
    const auto reuse = snapshot.candidate(sample.assignment, sample.routes, nullptr);
    const auto model = snapshot.candidate(sample.assignment, sample.routes, nullptr, nullptr, false, true, &model_calls);
    const auto dep = snapshot.candidate_with_cpu_dependency(sample.assignment, sample.routes, nullptr,
        dependency.has_value() ? &*dependency : nullptr, false, physical, dep_calls, verification);
    counts.dependency_calls += dep_calls;
    counts.dependency_fallbacks += dep_calls == 0 ? 1 : 0;
    counts.model_calls += model_calls;
    std::uint64_t combined_physical = 0, combined_dep = 0, combined_verification = 0;
    const auto combined = snapshot.candidate_with_cpu_dependency(sample.assignment, sample.routes, &*objective,
        dependency.has_value() ? &*dependency : nullptr, true, combined_physical, combined_dep, combined_verification);
    const detail::CfgrCandidateKey key{sample.assignment, sample.routes};
    check(full_cache.find(key) == nullptr && reuse_cache.find(key) == nullptr && combined_cache.find(key) == nullptr,
          counts, "unique assignment and route key");
    full_cache.insert(key, full);
    reuse_cache.insert(key, reuse);
    combined_cache.insert(key, combined);
    const auto* cached = full_cache.find(key);
    const auto* reused_cached = reuse_cache.find(key);
    const auto* combined_cached = combined_cache.find(key);
    check(cached != nullptr && reused_cached != nullptr && combined_cached != nullptr,
          counts, "cache hits");
    if (cached == nullptr || reused_cached == nullptr || combined_cached == nullptr) continue;
    counts.cache_hits += 3;
    const std::vector<SolverCandidateResult> arms{full, incremental, reuse, *cached,
                                                   *reused_cached, dep, *combined_cached, model};
    for (const auto& arm : arms) {
      ++counts.arm_checks;
      check(same_candidate(*expected, arm) && same_candidate(full, arm), counts,
            "candidate arm " + std::to_string(index));
    }
    if (cpu) {
      for (std::size_t changed = 1; changed < sample.assignment.size(); ++changed) {
        auto prior = sample.assignment; prior[changed] = 1 - prior[changed];
        const auto state = detail::CfgrCpuDependencyState::create(snapshot.input(), prior, 1000);
        std::uint64_t calls = 0, partial = 0, verifies = 0;
        const auto result = snapshot.candidate_with_cpu_dependency(sample.assignment, sample.routes, nullptr,
            state.has_value() ? &*state : nullptr, false, calls, partial, verifies);
        counts.dependency_calls += partial;
        check(state.has_value() && partial == 1 && same_candidate(*expected, result), counts,
              "CPU complete one-function transition");
      }
    }
  }
}

const char* search_status(const CfgrSearchStatus status) {
  switch (status) {
    case CfgrSearchStatus::CandidateFound: return "candidate_found";
    case CfgrSearchStatus::NoFeasibleCandidate: return "no_feasible_candidate";
    case CfgrSearchStatus::NoRouteCandidate: return "no_route_candidate";
    case CfgrSearchStatus::SearchLimitReached: return "search_limit_reached";
    case CfgrSearchStatus::InvalidInput: return "invalid_input";
    case CfgrSearchStatus::UnsupportedNumericRange: return "unsupported_numeric_range";
    case CfgrSearchStatus::FinalValidationFailed: return "final_validation_failed";
  }
  return "unknown";
}

void print_indices(const std::vector<std::size_t>& indices) {
  std::cout << '[';
  for (std::size_t index = 0; index < indices.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << indices[index];
  }
  std::cout << ']';
}

void verify_search_arms(const std::string& id, const MappingSolverInput& input,
                        const bool cpu, Counts& counts) {
  CfgrMultiSearchLimits limits{500, 500, 500, 4, 5'000'000'000ULL, {}};
  limits.wall_clock_ns = [] { return std::uint64_t{0}; };
  limits.overall_clock_ns = [] { return std::uint64_t{0}; };
  std::optional<CfgrMultiSearchResult> baseline;
  const std::vector<std::string> names{"full", "incremental", "reuse", "cache",
                                       "reuse_cache", "dependency", "combined"};
  for (int arm = 0; arm < 7; ++arm) {
    limits.incremental_objective_enabled = arm == 1 || arm == 6;
    limits.input_validation_reuse_enabled = arm == 2 || arm == 4 || arm == 6;
    limits.candidate_cache_capacity = arm == 3 || arm == 4 || arm == 6 ? 256 : 0;
    limits.dependency_partial_validation_enabled = arm == 5 || arm == 6;
    const auto result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    check(result.candidate.has_value() && result.final_incumbent_validation_calls == 1 &&
              result.final_incumbent_validation_passed &&
              result.candidate_availability == CfgrCandidateAvailability::VerifiedWithinLimit &&
              result.route_candidate_evaluations <= 500 &&
              result.assignment_candidates_examined <= 500 && result.function_groups_examined <= 500,
          counts, "search result and logical cap arm " + std::to_string(arm));
    if (!result.candidate.has_value()) continue;
    const auto expected = cfgr_study::oracle(input, result.assignment_node_indices, result.route_candidate_indices);
    const auto full = mapping_from_solver_indices(input, result.assignment_node_indices, result.route_candidate_indices);
    check(expected.has_value() && same_candidate(*expected, full) && same_candidate(full, *result.candidate),
          counts, "independent returned search candidate arm " + std::to_string(arm));
    if (cpu) check(counts.best.has_value() && same_objective(*result.candidate->objective, *counts.best),
                   counts, "CPU finite optimum arm " + std::to_string(arm));
    if (arm == 5 || arm == 6)
      check(cpu ? result.dependency_partial_validation_calls > 0
                : result.dependency_partial_validation_calls == 0 && result.dependency_partial_fallbacks > 0,
            counts, "dependency activation or diversified fallback");
    if (baseline.has_value())
      check(result.status == baseline->status && result.assignment_node_indices == baseline->assignment_node_indices &&
                result.route_candidate_indices == baseline->route_candidate_indices &&
                same_candidate(*result.candidate, *baseline->candidate) &&
                result.route_candidate_evaluations == baseline->route_candidate_evaluations &&
                result.assignment_candidates_examined == baseline->assignment_candidates_examined &&
                result.function_groups_examined == baseline->function_groups_examined,
            counts, "search arm preserves candidate keys and logical work");
    else baseline = result;
    std::cout << id << " search_arm=" << names[static_cast<std::size_t>(arm)]
              << " status=" << search_status(result.status) << " assignment=";
    print_indices(result.assignment_node_indices);
    std::cout << " routes=";
    print_indices(result.route_candidate_indices);
    std::cout << " objective_numerator=" << result.candidate->objective->numerator
              << " objective_denominator=" << result.candidate->objective->denominator
              << " independent_match=" << (expected.has_value() && same_candidate(*expected, *result.candidate) ? 1 : 0)
              << " logical_routes=" << result.route_candidate_evaluations
              << " cache_hits=" << result.candidate_cache_hits
              << " input_reuses=" << result.solver_input_validation_reuses
              << " dependency_calls=" << result.dependency_partial_validation_calls
              << " dependency_fallbacks=" << result.dependency_partial_fallbacks
              << " search_incremental_execution=unobservable\n";
    ++counts.search_verified;
  }
}

MappingSolverInput diversified(std::size_t size, std::size_t fanout, std::size_t pairs, std::uint64_t seed) {
  return make_diversified_input({size, 4, 3, 2, fanout, pairs, 0, 0, 4'000'000, 100'000'000,
                                 1'000'000, SizeControlledPartition::Train, seed,
                                 SolverObjectiveKind::RobustWorst, {1, 10, 1, 1'000'000, 1'000'000}});
}

Counts run(const std::string& id, const MappingSolverInput& input, const bool cpu,
           const std::uint64_t expected_fingerprint) {
  Counts counts;
  const auto observed_fingerprint = cfgr_study::fingerprint(input);
  check(observed_fingerprint == expected_fingerprint, counts, id + " fixture fingerprint drift");
  check(cfgr_study::supported_domain(input), counts, id + " bounded independent domain");
  check(validate_mapping_solver_input(input).status == MappingSolverInputStatus::Ready, counts, id + " input ready");
  const auto samples = candidates(input, cpu, counts);
  check(samples.size() == (cpu ? 32 : 2 * input.problem.functions.size() + 4), counts, id + " preregistered sample count");
  if (counts.failures == 0) verify_candidate_arms(input, cpu, samples, counts);
  if (counts.failures == 0) verify_search_arms(id, input, cpu, counts);
  check(counts.search_verified == 7 && counts.arm_checks == counts.samples * 8 &&
            counts.cache_hits == counts.samples * 3 &&
            counts.model_calls == counts.samples - counts.invalid &&
            (cpu ? counts.samples == 32 && counts.feasible == 31 && counts.infeasible == 1 &&
                       counts.invalid == 0 && counts.dependency_calls == 160 && counts.dependency_fallbacks == 0
                 : counts.invalid == 1 &&
                       counts.infeasible == (input.problem.relations.empty() ? 0U : 9U) &&
                       counts.dependency_calls == 0 && counts.dependency_fallbacks == counts.samples),
        counts, id + " coverage and activation counts");
  std::cout << id << " fnv1a64=" << observed_fingerprint
            << " functions=" << input.problem.functions.size() << " nodes=" << input.problem.nodes.size()
            << " scenarios=" << input.problem.scenarios.size() << " edges=" << input.problem.edges.size()
            << " samples=" << counts.samples << " feasible=" << counts.feasible << " infeasible=" << counts.infeasible
            << " invalid=" << counts.invalid << " arm_checks=" << counts.arm_checks
            << " cache_hits=" << counts.cache_hits << " dependency_calls=" << counts.dependency_calls
            << " dependency_fallbacks=" << counts.dependency_fallbacks << " model_calls=" << counts.model_calls
            << " search_candidates_verified=" << counts.search_verified
            << " sample_best_numerator=" << (counts.best.has_value() ? counts.best->numerator : 0)
            << " denominator=" << (counts.best.has_value() ? counts.best->denominator : 0)
            << " mismatches=" << counts.failures << '\n';
  return counts;
}
}

int main() {
  std::uint64_t failures = 0;
  failures += run("cpu-control", make_input("cpu-dependency", SolverObjectiveKind::RobustWorst), true,
                  2'855'060'836'789'411'248ULL).failures;
  const std::vector<std::size_t> sizes{8, 16};
  const std::vector<std::uint64_t> seeds{31001, 31009, 31013};
  const std::uint64_t identities[2][2][3] = {
      {{3'359'810'817'170'704'762ULL, 9'677'674'453'708'813'974ULL, 2'628'392'498'582'414'270ULL},
       {11'744'997'088'616'099'956ULL, 16'981'025'037'012'461'324ULL, 13'169'734'032'760'202'871ULL}},
      {{17'779'749'430'805'540'624ULL, 6'954'069'891'546'919'611ULL, 2'886'575'377'701'260'228ULL},
       {12'155'649'284'133'176'848ULL, 13'854'090'480'778'484'998ULL, 11'708'631'610'404'870'317ULL}}};
  for (std::size_t size_index = 0; size_index < sizes.size(); ++size_index)
    for (std::size_t density = 0; density < 2; ++density)
      for (std::size_t seed_index = 0; seed_index < seeds.size(); ++seed_index) {
        const auto size = sizes[size_index];
        const auto seed = seeds[seed_index];
        const bool high = density == 1;
        const auto id = "diverse-" + std::to_string(size) + (high ? "-high-" : "-low-") + std::to_string(seed);
        failures += run(id, diversified(size, high ? 3 : 1, high ? 2 : 0, seed), false,
                        identities[size_index][density][seed_index]).failures;
      }
  return failures == 0 ? 0 : 1;
}
