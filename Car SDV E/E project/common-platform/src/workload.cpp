#include "cp02/workload.hpp"

#include <limits>
#include <set>

namespace zonalsdv::common {
namespace {

struct JobIdLess {
  bool operator()(const JobId& left, const JobId& right) const {
    if (left.task_id != right.task_id) {
      return left.task_id < right.task_id;
    }
    return left.sequence < right.sequence;
  }
};

}

ReleaseResult generate_releases(const TaskSpec& task,
                                const Nanoseconds run_origin_ns,
                                const ReleaseCount release_count) {
  if (task.task_id.empty()) {
    return ContractError::InvalidTaskId;
  }
  if (task.period_ns == 0) {
    return ContractError::ZeroPeriod;
  }
  if (task.relative_deadline_ns == 0) {
    return ContractError::ZeroDeadline;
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

  const auto maximum = std::numeric_limits<Nanoseconds>::max();
  for (ReleaseCount sequence = 0; sequence < release_count; ++sequence) {
    if (sequence > (maximum - run_origin_ns) / task.period_ns) {
      return ContractError::ReleaseTimeOverflow;
    }
    const auto release_ns = run_origin_ns + sequence * task.period_ns;
    if (task.relative_deadline_ns > maximum - release_ns) {
      return ContractError::DeadlineOverflow;
    }
    releases.push_back(JobRelease{
        JobId{task.task_id, sequence},
        release_ns,
        release_ns + task.relative_deadline_ns,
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
  std::set<JobId, JobIdLess> expected_ids;
  for (const auto& release : releases) {
    if (release.id.task_id.empty()) {
      return ContractError::InvalidTaskId;
    }
    if (release.deadline_ns <= release.release_ns) {
      return ContractError::InvalidReleaseDeadline;
    }
    if (!expected_ids.insert(release.id).second) {
      return ContractError::DuplicateReleaseId;
    }
  }

  std::set<JobId, JobIdLess> observed_ids;
  Accounting accounting{releases.size(), 0, 0, 0, 0};
  for (const auto& outcome : outcomes) {
    if (expected_ids.find(outcome.id) == expected_ids.end()) {
      return ContractError::UnknownOutcomeJob;
    }
    if (!observed_ids.insert(outcome.id).second) {
      return ContractError::DuplicateOutcome;
    }

    switch (outcome.status) {
      case TerminalStatus::CompletedOnTime:
        ++accounting.completed_on_time;
        break;
      case TerminalStatus::Late:
        ++accounting.late;
        break;
      case TerminalStatus::Dropped:
        ++accounting.dropped;
        break;
      case TerminalStatus::UnfinishedAfterDrain:
        ++accounting.unfinished_after_drain;
        break;
      default:
        return ContractError::InvalidTerminalStatus;
    }
  }

  if (observed_ids.size() != expected_ids.size()) {
    return ContractError::MissingOutcome;
  }
  return accounting;
}

}
