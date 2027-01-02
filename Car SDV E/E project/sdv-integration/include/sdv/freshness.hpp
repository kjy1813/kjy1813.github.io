#pragma once

#include "cp02/workload.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace zonalsdv::sdv {

enum class ClockComparisonStatus {
  SameDomain,
  Incomparable,
};

enum class FreshnessOutcome {
  Valid,
  Stale,
  Unknown,
};

enum class FreshnessUnknownReason {
  ClockDomainIncomparable,
  SourceTimeAfterCheck,
  ClockUncertaintyInsufficient,
};

struct SyntheticSourceSample {
  std::string source_id;
  std::string signal_id;
  std::uint64_t sequence;
  std::uint64_t source_timestamp_ns;
  std::string source_clock_domain_id;
};

struct ResultFreshnessSpec {
  SyntheticSourceSample source;
  std::string check_clock_domain_id;
  std::uint64_t freshness_limit_ns;
  std::optional<std::uint64_t> clock_offset_uncertainty_ns;
  std::optional<std::uint64_t> freshness_uncertainty_limit_ns;
};

struct FreshnessCheck {
  zonalsdv::common::JobId id;
  SyntheticSourceSample source;
  std::string check_clock_domain_id;
  ClockComparisonStatus clock_comparison_status;
  std::uint64_t check_timestamp_ns;
  std::uint64_t freshness_limit_ns;
  std::optional<std::uint64_t> clock_offset_uncertainty_ns;
  std::optional<std::uint64_t> freshness_uncertainty_limit_ns;
  std::optional<std::uint64_t> age_ns;
  FreshnessOutcome outcome;
  std::optional<FreshnessUnknownReason> unknown_reason;
};

[[nodiscard]] bool valid_result_freshness_spec(
    const zonalsdv::common::JobId& id, std::uint64_t actual_release_ns,
    const ResultFreshnessSpec& spec) noexcept;

[[nodiscard]] FreshnessCheck evaluate_result_freshness(
    const zonalsdv::common::JobId& id, const ResultFreshnessSpec& spec,
    std::uint64_t check_timestamp_ns);

}
