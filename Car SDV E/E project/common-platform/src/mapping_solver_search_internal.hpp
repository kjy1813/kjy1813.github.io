#pragma once

#include "ee/mapping_solver.hpp"

#include <chrono>
#include <optional>
#include <vector>

namespace zonalsdv::ee::detail {

enum class SearchEvaluationStatus {
  Complete,
  LimitReached,
  WallTimeLimitReached,
  Unsupported,
  Invalid,
};

struct SearchCandidate {
  std::vector<std::size_t> assignments;
  std::vector<std::size_t> routes;
  SolverCandidateResult candidate;
};

struct SearchAssignmentEvaluation {
  SearchEvaluationStatus status{SearchEvaluationStatus::Complete};
  std::optional<SearchCandidate> best;
};

class SearchDeadline {
 public:
  explicit SearchDeadline(std::uint64_t maximum_wall_time_ns);

  [[nodiscard]] bool observe();
  [[nodiscard]] std::uint64_t elapsed_ns() const noexcept;

 private:
  std::chrono::steady_clock::time_point started_;
  std::uint64_t maximum_wall_time_ns_;
  std::uint64_t elapsed_ns_{};
};

[[nodiscard]] SearchAssignmentEvaluation evaluate_search_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignments,
    ScenarioAwareSearchLimits limits, SearchDeadline& deadline,
    ScenarioAwareSearchResult& result);

[[nodiscard]] SearchAssignmentEvaluation construct_search_candidate(
    const MappingSolverInput& input, ScenarioAwareSearchLimits limits,
    SearchDeadline& deadline, ScenarioAwareSearchResult& result);

[[nodiscard]] bool observe_search_deadline(SearchDeadline& deadline,
                                           ScenarioAwareSearchResult& result);

void retain_search_candidate(ScenarioAwareSearchResult& result,
                             const SearchCandidate& candidate);

[[nodiscard]] ScenarioAwareSearchStatus heuristic_failure_status(
    const ScenarioAwareSearchResult& result,
    std::uint64_t evaluations_before,
    std::uint64_t missing_routes_before);

[[nodiscard]] ScenarioAwareSearchStatus map_search_evaluation_status(
    SearchEvaluationStatus status);

[[nodiscard]] bool search_node_is_allowed(const MappingSolverInput& input,
                                          std::size_t function_index,
                                          std::size_t node_index);

}
