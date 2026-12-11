#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace zonalsdv::common {

using Nanoseconds = std::uint64_t;
using ReleaseCount = std::uint64_t;

struct TaskSpec {
  std::string task_id;
  Nanoseconds period_ns;
  Nanoseconds relative_deadline_ns;
};

struct JobId {
  std::string task_id;
  ReleaseCount sequence;
};

struct JobRelease {
  JobId id;
  Nanoseconds release_ns;
  Nanoseconds deadline_ns;
};

enum class TerminalStatus {
  CompletedOnTime,
  Late,
  Dropped,
  UnfinishedAfterDrain,
};

struct TerminalOutcome {
  JobId id;
  TerminalStatus status;
};

struct Accounting {
  std::size_t released;
  std::size_t completed_on_time;
  std::size_t late;
  std::size_t dropped;
  std::size_t unfinished_after_drain;
};

enum class ContractError {
  InvalidTaskId,
  ZeroPeriod,
  ZeroDeadline,
  ReleaseCountTooLarge,
  ReleaseTimeOverflow,
  DeadlineOverflow,
  InvalidReleaseDeadline,
  DuplicateReleaseId,
  UnknownOutcomeJob,
  DuplicateOutcome,
  MissingOutcome,
  InvalidTerminalStatus,
};

using ReleaseResult = std::variant<std::vector<JobRelease>, ContractError>;
using AccountingResult = std::variant<Accounting, ContractError>;

[[nodiscard]] ReleaseResult generate_releases(const TaskSpec& task,
                                              Nanoseconds run_origin_ns,
                                              ReleaseCount release_count);

[[nodiscard]] TerminalStatus classify_completion(Nanoseconds deadline_ns,
                                                  Nanoseconds finish_ns) noexcept;

[[nodiscard]] AccountingResult account_terminal_outcomes(
    const std::vector<JobRelease>& releases,
    const std::vector<TerminalOutcome>& outcomes);

}
