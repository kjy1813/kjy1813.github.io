#include "cp02/workload.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace {

using zonalsdv::common::Accounting;
using zonalsdv::common::ContractError;
using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TaskSpec;
using zonalsdv::common::TerminalOutcome;
using zonalsdv::common::TerminalReason;
using zonalsdv::common::TerminalStatus;
using zonalsdv::common::account_terminal_outcomes;
using zonalsdv::common::classify_completion;
using zonalsdv::common::generate_releases;

struct OutcomeData {
  TerminalStatus status;
  std::optional<TerminalReason> reason;
  std::uint64_t terminal_ns;
  std::optional<std::uint64_t> work_completion_ns;
  std::optional<std::uint64_t> result_delivery_ns;
};

TerminalOutcome outcome(const JobRelease& release, const OutcomeData& data) {
  return {release.id, data.status, data.reason, data.terminal_ns,
          data.work_completion_ns, data.result_delivery_ns};
}

int failures = 0;

void check(bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

template <typename Result>
bool has_error(const Result& result, ContractError expected) {
  const auto* error = std::get_if<ContractError>(&result);
  return error != nullptr && *error == expected;
}

void test_periodic_releases_use_origin_and_integer_periods() {
  const TaskSpec task{"synthetic-control", 10, 8, 0, std::nullopt};
  const auto result = generate_releases(task, "run-1", 100, 4);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&result);

  check(releases != nullptr, "valid task produces releases");
  if (releases == nullptr) {
    return;
  }

  check(releases->size() == 4, "release count matches requested count");
  check((*releases)[0].id.sequence == 0 && (*releases)[0].id.run_id == "run-1" &&
            (*releases)[0].release_ns == 100 &&
            (*releases)[0].deadline_ns == 108,
        "first release uses run origin");
  check((*releases)[1].id.sequence == 1 && (*releases)[1].release_ns == 110 &&
            (*releases)[1].deadline_ns == 118,
        "second release uses origin plus one period");
  check((*releases)[3].id.sequence == 3 && (*releases)[3].release_ns == 130 &&
            (*releases)[3].deadline_ns == 138,
        "later releases do not accumulate prior wake-up lateness");
}

void test_invalid_task_and_timestamp_overflow_are_rejected() {
  check(has_error(generate_releases(TaskSpec{"", 10, 8, 0, std::nullopt}, "run-1", 0, 1),
                  ContractError::InvalidTaskId),
        "empty task ID rejected");
  check(has_error(generate_releases(TaskSpec{"task", 0, 8, 0, std::nullopt}, "run-1", 0, 1),
                  ContractError::ZeroPeriod),
        "zero period rejected");
  check(has_error(generate_releases(TaskSpec{"task", 10, 0, 0, std::nullopt}, "run-1", 0, 1),
                  ContractError::ZeroDeadline),
        "zero relative deadline rejected");

  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  check(has_error(generate_releases(TaskSpec{"task", 10, 1, 0, std::nullopt}, "run-1", maximum - 5, 2),
                  ContractError::ReleaseTimeOverflow),
        "release timestamp overflow rejected");
  check(has_error(generate_releases(TaskSpec{"task", 10, 5, 0, std::nullopt}, "run-1", maximum - 3, 1),
                  ContractError::DeadlineOverflow),
        "absolute deadline overflow rejected");
  const auto empty_result = generate_releases(TaskSpec{"task", 10, 5, 0, std::nullopt}, "run-1", 10, 0);
  const auto* empty_releases = std::get_if<std::vector<JobRelease>>(&empty_result);
  check(empty_releases != nullptr && empty_releases->empty(),
        "zero requested releases returns an empty schedule");
}

void test_completion_boundary_is_inclusive() {
  check(classify_completion(108, 108) == TerminalStatus::CompletedOnTime,
        "completion exactly at deadline is on time");
  check(classify_completion(108, 109) == TerminalStatus::Late,
        "completion after deadline is late");
}

void test_terminal_outcomes_conserve_releases() {
  const auto release_result = generate_releases(TaskSpec{"task", 10, 8, 0, std::nullopt}, "run-1", 100, 4);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&release_result);
  check(releases != nullptr, "accounting fixture releases are generated");
  if (releases == nullptr) {
    return;
  }
  const std::vector<TerminalOutcome> outcomes{
      outcome((*releases)[0], {TerminalStatus::CompletedOnTime, std::nullopt, 108, 105, 108}),
      outcome((*releases)[1], {TerminalStatus::Late, std::nullopt, 119, 114, 119}),
      outcome((*releases)[2], {TerminalStatus::Dropped, TerminalReason::QueueFull, 122,
                                std::nullopt, std::nullopt}),
      outcome((*releases)[3], {TerminalStatus::UnfinishedAfterDrain,
                                TerminalReason::DrainTimeout, 150, std::nullopt,
                                std::nullopt}),
  };
  const auto result = account_terminal_outcomes(*releases, outcomes);
  const auto* accounting = std::get_if<Accounting>(&result);

  check(accounting != nullptr, "complete outcome set is accepted");
  if (accounting == nullptr) {
    return;
  }
  check(accounting->released == 4, "all releases are counted");
  check(accounting->completed_on_time == 1 && accounting->late == 1 &&
            accounting->dropped == 1 && accounting->expired == 0 &&
            accounting->unfinished_after_drain == 1,
        "terminal classes are counted separately");
  check(accounting->released == accounting->completed_on_time + accounting->late +
                                    accounting->dropped + accounting->expired +
                                    accounting->unfinished_after_drain,
        "terminal classes conserve all released jobs");
}

void test_duplicate_unknown_and_missing_outcomes_are_rejected() {
  const auto release_result = generate_releases(TaskSpec{"task", 10, 8, 0, std::nullopt}, "run-1", 100, 2);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&release_result);
  check(releases != nullptr, "accounting negative-case releases are generated");
  if (releases == nullptr) {
    return;
  }
  const std::vector<TerminalOutcome> duplicate{
      outcome((*releases)[0], {TerminalStatus::CompletedOnTime, std::nullopt, 108, 105, 108}),
      outcome((*releases)[0], {TerminalStatus::Late, std::nullopt, 109, 105, 109}),
  };
  check(has_error(account_terminal_outcomes(*releases, duplicate),
                  ContractError::DuplicateOutcome),
        "duplicate terminal outcome rejected");

  const std::vector<TerminalOutcome> unknown{
      {JobId{"other-task", 0, "run-1"}, TerminalStatus::Dropped,
       TerminalReason::QueueFull, 100, std::nullopt, std::nullopt},
      outcome((*releases)[1], {TerminalStatus::CompletedOnTime, std::nullopt, 118, 115, 118}),
  };
  check(has_error(account_terminal_outcomes(*releases, unknown),
                  ContractError::UnknownOutcomeJob),
        "outcome for unknown job rejected");

  const std::vector<TerminalOutcome> missing{
      outcome((*releases)[0], {TerminalStatus::CompletedOnTime, std::nullopt, 108, 105, 108}),
  };
  check(has_error(account_terminal_outcomes(*releases, missing),
                  ContractError::MissingOutcome),
        "missing post-drain outcome rejected");

  auto duplicate_releases = *releases;
  duplicate_releases[1].id = duplicate_releases[0].id;
  check(has_error(account_terminal_outcomes(duplicate_releases, {}),
                  ContractError::DuplicateReleaseId),
        "duplicate release identity rejected");

  const std::vector<JobRelease> invalid_release{
      {JobId{"task", 0, "run-1"}, 100, 100, std::nullopt},
  };
  check(has_error(account_terminal_outcomes(invalid_release, {}),
                  ContractError::InvalidReleaseDeadline),
        "non-positive relative deadline rejected");

  const std::vector<TerminalOutcome> invalid_status{
      {(*releases)[0].id, static_cast<TerminalStatus>(255), std::nullopt, 100,
       std::nullopt, std::nullopt},
      outcome((*releases)[1], {TerminalStatus::CompletedOnTime, std::nullopt, 118, 115, 118}),
  };
  check(has_error(account_terminal_outcomes(*releases, invalid_status),
                  ContractError::InvalidTerminalStatus),
        "unknown terminal status rejected");

  const auto empty_accounting = account_terminal_outcomes({}, {});
  const auto* empty_counts = std::get_if<Accounting>(&empty_accounting);
  check(empty_counts != nullptr && empty_counts->released == 0,
        "empty run has valid zero accounting");
}

}

int main() {
  test_periodic_releases_use_origin_and_integer_periods();
  test_invalid_task_and_timestamp_overflow_are_rejected();
  test_completion_boundary_is_inclusive();
  test_terminal_outcomes_conserve_releases();
  test_duplicate_unknown_and_missing_outcomes_are_rejected();
  return failures == 0 ? 0 : 1;
}
