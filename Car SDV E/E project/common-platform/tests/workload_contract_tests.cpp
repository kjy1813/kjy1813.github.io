#include "cp02/workload.hpp"

#include <cmath>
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
using zonalsdv::common::generate_releases;
using zonalsdv::common::is_valid_run_id;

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

void test_run_identity_phase_and_deadline_validation() {
  const auto releases_result =
      generate_releases(TaskSpec{"control", 10, 8, 3, std::nullopt}, "run-a", 100, 3);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&releases_result);
  check(releases != nullptr, "run-scoped phase-offset releases are generated");
  if (releases == nullptr) {
    return;
  }
  check((*releases)[0].id.run_id == "run-a" &&
            (*releases)[0].id.task_id == "control" &&
            (*releases)[0].id.sequence == 0 && (*releases)[0].release_ns == 103,
        "job identity contains run, task and sequence with phase offset");
  check((*releases)[2].release_ns == 123 && (*releases)[2].deadline_ns == 131,
        "phase releases use origin plus offset and integer period index");

  check(has_error(generate_releases(TaskSpec{"control", 10, 8, 0, std::nullopt}, "", 0, 1),
                  ContractError::InvalidRunId),
        "empty run ID rejected");
  check(!is_valid_run_id("-formula") &&
            !is_valid_run_id(std::string(zonalsdv::common::max_run_id_bytes + 1, 'a')),
        "run ID rejects spreadsheet formulas and excessive byte length");
  check(has_error(generate_releases(TaskSpec{"control", 10, 11, 0, std::nullopt}, "run-a", 0, 1),
                  ContractError::DeadlineExceedsPeriod),
        "relative deadline greater than period rejected");
  check(has_error(generate_releases(TaskSpec{"control", 10, 8, 0, 0}, "run-a", 0, 1),
                  ContractError::ZeroTtl),
        "zero TTL rejected");
  check(has_error(generate_releases(
                      TaskSpec{"control", 10, 1, 0, std::uint64_t{5}}, "run-a",
                      std::numeric_limits<std::uint64_t>::max() - 2, 1),
                  ContractError::TtlExpiryOverflow),
        "TTL expiry overflow rejected");
  check(has_error(generate_releases(
                      TaskSpec{"control", 10, 8, 4, std::nullopt}, "run-a",
                      std::numeric_limits<std::uint64_t>::max() - 2, 1),
                  ContractError::ReleaseTimeOverflow),
        "phase-offset addition overflow rejected");
  const auto empty_overflow_result = generate_releases(
      TaskSpec{"control", 10, 10, 1, std::nullopt}, "run-a",
      std::numeric_limits<std::uint64_t>::max(), 0);
  const auto* empty_overflow_releases =
      std::get_if<std::vector<JobRelease>>(&empty_overflow_result);
  check(empty_overflow_releases != nullptr && empty_overflow_releases->empty(),
        "empty schedule avoids unnecessary phase arithmetic");

  const auto second_run_result =
      generate_releases(TaskSpec{"control", 10, 8, 0, std::nullopt}, "run-b", 100, 1);
  const auto* second_run = std::get_if<std::vector<JobRelease>>(&second_run_result);
  check(second_run != nullptr, "same task and sequence can be released in another run");
  if (second_run != nullptr) {
    const std::vector<JobRelease> cross_run_releases{(*releases)[0], (*second_run)[0]};
    const std::vector<TerminalOutcome> cross_run_outcomes{
        {{"control", 0, "run-a"}, TerminalStatus::CompletedOnTime, std::nullopt,
         108, 105, 108},
        {(*second_run)[0].id, TerminalStatus::CompletedOnTime, std::nullopt,
         108, 105, 108},
    };
    check(std::holds_alternative<Accounting>(
              account_terminal_outcomes(cross_run_releases, cross_run_outcomes)),
          "run ID scopes task sequence identity");
  }
}

void test_release_count_bound_precedes_timestamp_preflight() {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  check(has_error(generate_releases(
                      TaskSpec{"control", 10, 1, 0, std::nullopt}, "run-a",
                      maximum - 1, zonalsdv::common::max_generated_releases + 1),
                  ContractError::ReleaseCountTooLarge),
        "oversized release count is rejected before timestamp validation");
  check(has_error(generate_releases(
                      TaskSpec{"control", 10, 1, 0, std::nullopt}, "run-a",
                      maximum - 5, zonalsdv::common::max_generated_releases),
                  ContractError::ReleaseTimeOverflow),
        "large timestamp-overflow schedule is rejected before materialization");
}

void test_expiry_and_unique_deadline_miss_accounting() {
  const auto release_result =
      generate_releases(TaskSpec{"control", 10, 8, 0, std::nullopt}, "run-a", 100, 4);
  const auto* regular_releases = std::get_if<std::vector<JobRelease>>(&release_result);
  const auto ttl_release_result =
      generate_releases(TaskSpec{"control-ttl", 10, 8, 0, 5}, "run-a", 130, 1);
  const auto* ttl_releases = std::get_if<std::vector<JobRelease>>(&ttl_release_result);
  check(regular_releases != nullptr && ttl_releases != nullptr,
        "terminal fixture releases are generated");
  if (regular_releases == nullptr || ttl_releases == nullptr) {
    return;
  }
  auto releases = *regular_releases;
  releases.push_back((*ttl_releases)[0]);

  const std::vector<TerminalOutcome> outcomes{
      {releases[0].id, TerminalStatus::CompletedOnTime, std::nullopt, 107, 105, 107},
      {releases[1].id, TerminalStatus::Late, std::nullopt, 120, 114, 120},
      {releases[2].id, TerminalStatus::Dropped, TerminalReason::QueueFull, 122,
       std::nullopt, std::nullopt},
      {releases[4].id, TerminalStatus::Expired,
       TerminalReason::TtlExpiredAfterWork, 135, 134, std::nullopt},
      {releases[3].id, TerminalStatus::UnfinishedAfterDrain,
       TerminalReason::DrainTimeout, 150, std::nullopt, std::nullopt},
  };
  const auto accounting_result = account_terminal_outcomes(releases, outcomes);
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  check(accounting != nullptr, "valid five-category terminal outcomes are accepted");
  if (accounting == nullptr) {
    return;
  }
  check(accounting->expired == 1 && accounting->released == 5,
        "expired outcomes are conserved as their own terminal category");
  check(accounting->deadline_miss_count == 4,
        "each job without an on-time result delivery contributes one deadline miss");
  check(accounting->deadline_miss_rate.has_value() &&
            std::abs(*accounting->deadline_miss_rate - 0.8) < 1e-12,
        "deadline-miss rate uses released jobs as denominator");

  const auto empty_accounting = account_terminal_outcomes({}, {});
  const auto* empty = std::get_if<Accounting>(&empty_accounting);
  check(empty != nullptr && !empty->deadline_miss_rate.has_value(),
        "zero-release miss rate is undefined");
}

void test_terminal_reason_and_timestamp_matrix() {
  const auto release_result =
      generate_releases(TaskSpec{"control", 10, 8, 0, std::nullopt}, "run-a", 100, 1);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&release_result);
  check(releases != nullptr, "reason-matrix fixture release is generated");
  if (releases == nullptr) {
    return;
  }
  const auto& release = (*releases)[0];

  const std::vector<JobRelease> missing_run_id{
      {JobId{"control", 0, ""}, 100, 108, std::nullopt},
  };
  check(has_error(account_terminal_outcomes(missing_run_id, {}),
                  ContractError::InvalidRunId),
        "release with empty run identity rejected");
  const std::vector<JobRelease> invalid_ttl{
      {JobId{"control", 0, "run-a"}, 100, 108, 100},
  };
  check(has_error(account_terminal_outcomes(invalid_ttl, {}),
                  ContractError::InvalidReleaseTtl),
        "TTL expiry at release time rejected");

  check(has_error(account_terminal_outcomes(
                      *releases,
                      {{release.id, TerminalStatus::Dropped, std::nullopt, 101,
                        std::nullopt, std::nullopt}}),
                  ContractError::InvalidOutcomeSemantics),
        "dropped outcome without a terminal reason rejected");
  check(has_error(account_terminal_outcomes(
                      *releases,
                      {{release.id, TerminalStatus::CompletedOnTime,
                        TerminalReason::PolicyDrop, 107, 105, 107}}),
                  ContractError::InvalidOutcomeSemantics),
        "completed outcome with a terminal reason rejected");
  check(has_error(account_terminal_outcomes(
                      *releases,
                      {{release.id, TerminalStatus::CompletedOnTime, std::nullopt,
                        110, 105, 109}}),
                  ContractError::InvalidOutcomeSemantics),
        "on-time status with result after deadline rejected");
  check(has_error(account_terminal_outcomes(
                      *releases,
                      {{release.id, TerminalStatus::Dropped,
                        TerminalReason::ResultQueueFull, 107, std::nullopt,
                        std::nullopt}}),
                  ContractError::InvalidOutcomeSemantics),
        "result-queue drop without completed work rejected");
  check(std::holds_alternative<Accounting>(account_terminal_outcomes(
            *releases,
            {{release.id, TerminalStatus::Dropped, TerminalReason::HandlerFailed,
              107, std::nullopt, std::nullopt}})),
        "handler failure is a dropped terminal outcome without work completion");
  check(has_error(account_terminal_outcomes(
                      *releases,
                      {{release.id, TerminalStatus::Late, std::nullopt, 109, 107,
                        106}}),
                  ContractError::InvalidOutcomeSemantics),
        "delivery preceding work completion rejected");

  const auto ttl_release_result = generate_releases(
      TaskSpec{"control", 10, 8, 0, std::uint64_t{5}}, "run-a", 100, 1);
  const auto* ttl_releases =
      std::get_if<std::vector<JobRelease>>(&ttl_release_result);
  check(ttl_releases != nullptr, "TTL boundary fixture release is generated");
  if (ttl_releases != nullptr) {
    const auto ttl_release = (*ttl_releases)[0];
    check(has_error(account_terminal_outcomes(
                        *ttl_releases,
                        {{ttl_release.id, TerminalStatus::CompletedOnTime, std::nullopt,
                          105, 104, 105}}),
                    ContractError::InvalidOutcomeSemantics),
          "result delivered exactly at exclusive TTL expiry is rejected as on-time");
    check(std::holds_alternative<Accounting>(account_terminal_outcomes(
              *ttl_releases,
              {{ttl_release.id, TerminalStatus::Expired,
                TerminalReason::TtlExpiredAfterWork, 105, 104, std::nullopt}})),
          "work completing at TTL expiry maps to expired-after-work");
  }
}

}

int main() {
  test_run_identity_phase_and_deadline_validation();
  test_release_count_bound_precedes_timestamp_preflight();
  test_expiry_and_unique_deadline_miss_accounting();
  test_terminal_reason_and_timestamp_matrix();
  return failures == 0 ? 0 : 1;
}
