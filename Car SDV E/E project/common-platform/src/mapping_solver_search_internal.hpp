#pragma once

#include "ee/mapping_solver.hpp"

#include <chrono>
#include <optional>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {

class IncrementalObjectiveState;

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

struct SearchStartOutcome {
  SearchStartOutcome() = default;
  SearchStartOutcome(ScenarioAwareSearchStatus outcome_status,
                     std::optional<SearchCandidate> outcome_incumbent,
                     bool outcome_locally_optimal)
      : status(outcome_status),
        incumbent(std::move(outcome_incumbent)),
        locally_optimal(outcome_locally_optimal) {}

  ScenarioAwareSearchStatus status{ScenarioAwareSearchStatus::InvalidInput};
  std::optional<SearchCandidate> incumbent;
  bool locally_optimal{};
  std::optional<MappingSolverObjectiveValue> initial_objective;
};

struct InitializedSearchStart {
  SearchStartOutcome outcome;
  bool initialization_completed{};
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

struct SearchBudget {
  std::uint64_t three_function_move_combinations_examined{};
  std::uint64_t four_function_move_combinations_examined{};
};

struct SearchExecution {
  ScenarioAwareSearchLimits limits;
  SearchDeadline& deadline;
  ScenarioAwareSearchResult& result;
  SearchBudget& budget;
  bool record_profile_baseline;
};

struct ExactReassignmentCounters {
  std::uint64_t& budget_combinations_examined;
  std::uint64_t& result_combinations_examined;
  std::uint64_t* profile_combinations_examined;
  std::uint64_t* profile_candidate_evaluations;
};

struct ExactReassignmentScan {
  const MappingSolverInput& input;
  const std::vector<std::size_t>& assignments;
  const SearchCandidate& incumbent;
  ScenarioAwareSearchLimits limits;
  SearchDeadline& deadline;
  ScenarioAwareSearchResult& result;
  IncrementalObjectiveState* objective_state;
  std::size_t changed_function_count;
  std::uint64_t maximum_combinations;
  ExactReassignmentCounters counters;
};

struct ExactReassignmentOutcome {
  std::optional<SearchCandidate> best;
  std::optional<ScenarioAwareSearchStatus> stopped;
};

class ProfileElapsedTimer {
 public:
  explicit ProfileElapsedTimer(std::uint64_t* target);
  ~ProfileElapsedTimer();
  ProfileElapsedTimer(const ProfileElapsedTimer&) = delete;
  ProfileElapsedTimer& operator=(const ProfileElapsedTimer&) = delete;

 private:
  std::uint64_t* target_;
  std::chrono::steady_clock::time_point started_{};
};

void saturating_add_profile_value(std::uint64_t& target,
                                  std::uint64_t value);

void accumulate_search_profile(ScenarioAwareSearchProfile& total,
                               const ScenarioAwareSearchProfile& part);

[[nodiscard]] ScenarioAwareSearchProfile subtract_search_profile(
    const ScenarioAwareSearchProfile& after,
    const ScenarioAwareSearchProfile& before);

[[nodiscard]] bool search_profile_timing_attribution_known(
    const ScenarioAwareSearchProfile& after,
    const ScenarioAwareSearchProfile& before);

void finalize_search_profile_objective(ScenarioAwareSearchResult& result);

[[nodiscard]] ScenarioAwareStartProfile make_start_profile(
    std::size_t start_index, const ScenarioAwareSearchResult& result,
    const ScenarioAwareSearchProfile& work, bool timing_attribution_known,
    std::uint64_t elapsed_ns,
    std::uint64_t first_quota_elapsed_ns,
    std::uint64_t redistribution_elapsed_ns,
    ScenarioAwareSearchStatus termination, bool initialization_completed,
    bool locally_optimal,
    const std::optional<MappingSolverObjectiveValue>& initial_objective,
    const std::optional<MappingSolverObjectiveValue>& objective);

[[nodiscard]] SearchStartOutcome run_local_search_start(
    const MappingSolverInput& input, SearchExecution execution,
    const std::optional<ScenarioAwareSearchStart>& start);

[[nodiscard]] InitializedSearchStart initialize_local_search_start(
    const MappingSolverInput& input, SearchExecution execution,
    const std::optional<ScenarioAwareSearchStart>& start);

[[nodiscard]] SearchStartOutcome improve_local_search_start(
    const MappingSolverInput& input, SearchExecution execution,
    SearchCandidate incumbent);

[[nodiscard]] ExactReassignmentOutcome scan_exact_reassignments(
    ExactReassignmentScan scan);

[[nodiscard]] ScenarioAwareSearchResult run_balanced_multi_start_search(
    const MappingSolverInput& input, ScenarioAwareSearchLimits limits,
    const ScenarioAwareMultiStartConfig& config);

[[nodiscard]] ScenarioAwareSearchResult run_adaptive_multi_start_search(
    const MappingSolverInput& input, ScenarioAwareSearchLimits limits,
    const ScenarioAwareMultiStartConfig& config);

[[nodiscard]] ScenarioAwareSearchStatus reduce_balanced_search_status(
    const std::vector<ScenarioAwareSearchStatus>& statuses, bool wall_reached,
    bool has_incumbent);

[[nodiscard]] SearchAssignmentEvaluation evaluate_search_assignment(
    const MappingSolverInput& input,
    const std::vector<std::size_t>& assignments,
    ScenarioAwareSearchLimits limits, SearchDeadline& deadline,
    ScenarioAwareSearchResult& result,
    IncrementalObjectiveState* objective_state = nullptr);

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
