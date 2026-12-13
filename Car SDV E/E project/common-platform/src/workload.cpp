#include "cp02/workload.hpp"

#include <limits>
#include <map>
#include <set>

namespace zonalsdv::common {
namespace {

struct JobIdLess {
  bool operator()(const JobId& left, const JobId& right) const {
    if (left.run_id != right.run_id) {
      return left.run_id < right.run_id;
    }
    if (left.task_id != right.task_id) {
      return left.task_id < right.task_id;
    }
    return left.sequence < right.sequence;
  }
};

bool valid_reason_and_timestamps(const JobRelease& release,
                                const TerminalOutcome& outcome) {
  const auto has_work = outcome.work_completion_ns.has_value();
  const auto has_delivery = outcome.result_delivery_ns.has_value();
  const auto work_in_bounds =
      !has_work || (*outcome.work_completion_ns >= release.release_ns &&
                    *outcome.work_completion_ns <= outcome.terminal_ns);
  const auto delivery_in_bounds =
      !has_delivery || (*outcome.result_delivery_ns >= release.release_ns &&
                        *outcome.result_delivery_ns <= outcome.terminal_ns);
  const auto delivery_before_ttl =
      !has_delivery || !release.ttl_expiry_ns.has_value() ||
      *outcome.result_delivery_ns < *release.ttl_expiry_ns;
  if (outcome.terminal_ns < release.release_ns || !work_in_bounds ||
      !delivery_in_bounds || !delivery_before_ttl ||
      (has_work && has_delivery &&
       *outcome.result_delivery_ns < *outcome.work_completion_ns)) {
    return false;
  }

  switch (outcome.status) {
    case TerminalStatus::CompletedOnTime:
      return !outcome.reason.has_value() && has_work && has_delivery &&
             *outcome.result_delivery_ns <= release.deadline_ns;
    case TerminalStatus::Late:
      return !outcome.reason.has_value() && has_work && has_delivery &&
             *outcome.result_delivery_ns > release.deadline_ns;
    case TerminalStatus::Dropped:
      if (!outcome.reason.has_value() || has_delivery) {
        return false;
      }
      switch (*outcome.reason) {
        case TerminalReason::QueueFull:
        case TerminalReason::Superseded:
        case TerminalReason::InvalidInput:
        case TerminalReason::PolicyDrop:
          return !has_work;
        case TerminalReason::ResultQueueFull:
        case TerminalReason::ResultClockUnknown:
          return has_work;
        default:
          return false;
      }
    case TerminalStatus::Expired:
      if (!outcome.reason.has_value() || has_delivery) {
        return false;
      }
      switch (*outcome.reason) {
        case TerminalReason::TtlExpiredBeforeWork:
          return release.ttl_expiry_ns.has_value() &&
                 outcome.terminal_ns >= *release.ttl_expiry_ns && !has_work;
        case TerminalReason::TtlExpiredAfterWork:
          return release.ttl_expiry_ns.has_value() &&
                 outcome.terminal_ns >= *release.ttl_expiry_ns && has_work;
        case TerminalReason::InputFreshnessLimit:
          return !has_work;
        case TerminalReason::ResultFreshnessLimit:
          return has_work;
        default:
          return false;
      }
    case TerminalStatus::UnfinishedAfterDrain:
      return outcome.reason == TerminalReason::DrainTimeout && !has_work &&
             !has_delivery;
    default:
      return false;
  }
}

}

bool is_valid_run_id(const std::string_view run_id) noexcept {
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

ReleaseResult generate_releases(const TaskSpec& task,
                                const std::string& run_id,
                                const Nanoseconds run_origin_ns,
                                const ReleaseCount release_count) {
  if (!is_valid_run_id(run_id)) {
    return ContractError::InvalidRunId;
  }
  if (task.task_id.empty()) {
    return ContractError::InvalidTaskId;
  }
  if (task.period_ns == 0) {
    return ContractError::ZeroPeriod;
  }
  if (task.relative_deadline_ns == 0) {
    return ContractError::ZeroDeadline;
  }
  if (task.relative_deadline_ns > task.period_ns) {
    return ContractError::DeadlineExceedsPeriod;
  }
  if (task.ttl_ns.has_value() && *task.ttl_ns == 0) {
    return ContractError::ZeroTtl;
  }
  if constexpr (sizeof(std::size_t) < sizeof(ReleaseCount)) {
    if (release_count > std::numeric_limits<std::size_t>::max()) {
      return ContractError::ReleaseCountTooLarge;
    }
  }

  std::vector<JobRelease> releases;
  const auto count = static_cast<std::size_t>(release_count);
  if (count > releases.max_size()) {
    return ContractError::ReleaseCountTooLarge;
  }
  releases.reserve(count);
  if (release_count == 0) {
    return releases;
  }

  const auto maximum = std::numeric_limits<Nanoseconds>::max();
  if (task.task_phase_offset_ns > maximum - run_origin_ns) {
    return ContractError::ReleaseTimeOverflow;
  }
  const auto first_release_ns = run_origin_ns + task.task_phase_offset_ns;
  for (ReleaseCount sequence = 0; sequence < release_count; ++sequence) {
    if (sequence > (maximum - first_release_ns) / task.period_ns) {
      return ContractError::ReleaseTimeOverflow;
    }
    const auto release_ns = first_release_ns + sequence * task.period_ns;
    if (task.relative_deadline_ns > maximum - release_ns) {
      return ContractError::DeadlineOverflow;
    }
    std::optional<Nanoseconds> ttl_expiry_ns;
    if (task.ttl_ns.has_value()) {
      if (*task.ttl_ns > maximum - release_ns) {
        return ContractError::TtlExpiryOverflow;
      }
      ttl_expiry_ns = release_ns + *task.ttl_ns;
    }
    releases.push_back(JobRelease{
        JobId{task.task_id, sequence, run_id},
        release_ns,
        release_ns + task.relative_deadline_ns,
        ttl_expiry_ns,
    });
  }

  return releases;
}

TerminalStatus classify_completion(const Nanoseconds deadline_ns,
                                   const Nanoseconds finish_ns) noexcept {
  return finish_ns <= deadline_ns ? TerminalStatus::CompletedOnTime
                                  : TerminalStatus::Late;
}

AccountingResult account_terminal_outcomes(
    const std::vector<JobRelease>& releases,
    const std::vector<TerminalOutcome>& outcomes) {
  std::map<JobId, const JobRelease*, JobIdLess> expected_releases;
  for (const auto& release : releases) {
    if (!is_valid_run_id(release.id.run_id)) {
      return ContractError::InvalidRunId;
    }
    if (release.id.task_id.empty()) {
      return ContractError::InvalidTaskId;
    }
    if (release.deadline_ns <= release.release_ns) {
      return ContractError::InvalidReleaseDeadline;
    }
    if (release.ttl_expiry_ns.has_value() &&
        *release.ttl_expiry_ns <= release.release_ns) {
      return ContractError::InvalidReleaseTtl;
    }
    if (!expected_releases.emplace(release.id, &release).second) {
      return ContractError::DuplicateReleaseId;
    }
  }

  std::set<JobId, JobIdLess> observed_ids;
  Accounting accounting{releases.size(), 0, 0, 0, 0, 0, 0, std::nullopt};
  for (const auto& outcome : outcomes) {
    const auto release_it = expected_releases.find(outcome.id);
    if (release_it == expected_releases.end()) {
      return ContractError::UnknownOutcomeJob;
    }
    if (!observed_ids.insert(outcome.id).second) {
      return ContractError::DuplicateOutcome;
    }
    switch (outcome.status) {
      case TerminalStatus::CompletedOnTime:
      case TerminalStatus::Late:
      case TerminalStatus::Dropped:
      case TerminalStatus::Expired:
      case TerminalStatus::UnfinishedAfterDrain:
        break;
      default:
        return ContractError::InvalidTerminalStatus;
    }
    if (!valid_reason_and_timestamps(*release_it->second, outcome)) {
      return ContractError::InvalidOutcomeSemantics;
    }

    switch (outcome.status) {
      case TerminalStatus::CompletedOnTime:
        ++accounting.completed_on_time;
        break;
      case TerminalStatus::Late:
        ++accounting.late;
        ++accounting.deadline_miss_count;
        break;
      case TerminalStatus::Dropped:
        ++accounting.dropped;
        ++accounting.deadline_miss_count;
        break;
      case TerminalStatus::Expired:
        ++accounting.expired;
        ++accounting.deadline_miss_count;
        break;
      case TerminalStatus::UnfinishedAfterDrain:
        ++accounting.unfinished_after_drain;
        ++accounting.deadline_miss_count;
        break;
      default:
        return ContractError::InvalidTerminalStatus;
    }
  }

  if (observed_ids.size() != expected_releases.size()) {
    return ContractError::MissingOutcome;
  }
  if (accounting.released != 0) {
    accounting.deadline_miss_rate =
        static_cast<double>(accounting.deadline_miss_count) /
        static_cast<double>(accounting.released);
  }
  return accounting;
}

}
