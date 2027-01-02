#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace zonalsdv::common {

using Nanoseconds = std::uint64_t;
using ReleaseCount = std::uint64_t;
inline constexpr std::size_t max_run_id_bytes = 128;
inline constexpr ReleaseCount max_generated_releases = 1'000'000;

[[nodiscard]] inline bool is_valid_run_id(const std::string_view run_id) noexcept {
  if (run_id.empty() || run_id.size() > max_run_id_bytes) {
    return false;
  }
  const auto is_ascii_alphanumeric = [](const unsigned char character) {
    return (character >= 'a' && character <= 'z') ||
           (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9');
  };
  if (!is_ascii_alphanumeric(static_cast<unsigned char>(run_id.front()))) {
    return false;
  }
  for (const auto character : run_id) {
    const auto byte = static_cast<unsigned char>(character);
    if (!is_ascii_alphanumeric(byte) && byte != '-' && byte != '_') {
      return false;
    }
  }
  return true;
}

struct TaskSpec {
  std::string task_id;
  Nanoseconds period_ns;
  Nanoseconds relative_deadline_ns;
  Nanoseconds task_phase_offset_ns{};
  std::optional<Nanoseconds> ttl_ns;
};

struct JobId {
  std::string task_id;
  ReleaseCount sequence;
  std::string run_id;
};

struct JobRelease {
  JobId id;
  Nanoseconds release_ns;
  Nanoseconds deadline_ns;
  std::optional<Nanoseconds> ttl_expiry_ns;
};

enum class TerminalStatus {
  CompletedOnTime,
  Late,
  Dropped,
  Expired,
  UnfinishedAfterDrain,
};

enum class TerminalReason {
  QueueFull,
  Superseded,
  InvalidInput,
  PolicyDrop,
  ResultQueueFull,
  ResultClockUnknown,
  TtlExpiredBeforeWork,
  TtlExpiredAfterWork,
  InputFreshnessLimit,
  ResultFreshnessLimit,
  DrainTimeout,
  HandlerFailed,
};

struct TerminalOutcome {
  JobId id;
  TerminalStatus status;
  std::optional<TerminalReason> reason;
  Nanoseconds terminal_ns;
  std::optional<Nanoseconds> work_completion_ns;
  std::optional<Nanoseconds> result_delivery_ns;
};

struct Accounting {
  std::size_t released;
  std::size_t completed_on_time;
  std::size_t late;
  std::size_t dropped;
  std::size_t expired;
  std::size_t unfinished_after_drain;
  std::size_t deadline_miss_count;
  std::optional<double> deadline_miss_rate;
};

enum class ContractError {
  InvalidTaskId,
  InvalidRunId,
  ZeroPeriod,
  ZeroDeadline,
  DeadlineExceedsPeriod,
  ZeroTtl,
  ReleaseCountTooLarge,
  ReleaseTimeOverflow,
  DeadlineOverflow,
  TtlExpiryOverflow,
  InvalidReleaseDeadline,
  InvalidReleaseTtl,
  DuplicateReleaseId,
  UnknownOutcomeJob,
  DuplicateOutcome,
  MissingOutcome,
  InvalidTerminalStatus,
  InvalidOutcomeSemantics,
};

using ReleaseResult = std::variant<std::vector<JobRelease>, ContractError>;
using AccountingResult = std::variant<Accounting, ContractError>;

[[nodiscard]] ReleaseResult generate_releases(const TaskSpec& task,
                                              const std::string& run_id,
                                              Nanoseconds run_origin_ns,
                                              ReleaseCount release_count);

[[nodiscard]] TerminalStatus classify_completion(Nanoseconds deadline_ns,
                                                  Nanoseconds finish_ns) noexcept;

[[nodiscard]] AccountingResult account_terminal_outcomes(
    const std::vector<JobRelease>& releases,
    const std::vector<TerminalOutcome>& outcomes);

}
