#include "sdv/freshness.hpp"

namespace zonalsdv::sdv {

bool valid_result_freshness_spec(const zonalsdv::common::JobId&,
                                 const std::uint64_t actual_release_ns,
                                 const ResultFreshnessSpec& spec) noexcept {
  return !spec.source.source_id.empty() && !spec.source.signal_id.empty() &&
         !spec.source.source_clock_domain_id.empty() &&
         !spec.check_clock_domain_id.empty() && spec.freshness_limit_ns > 0 &&
         spec.source.source_timestamp_ns > 0 &&
         (spec.source.source_clock_domain_id != spec.check_clock_domain_id ||
          spec.source.source_timestamp_ns <= actual_release_ns);
}

FreshnessCheck evaluate_result_freshness(
    const zonalsdv::common::JobId& id, const ResultFreshnessSpec& spec,
    const std::uint64_t check_timestamp_ns) {
  FreshnessCheck check{id,
                       spec.source,
                       spec.check_clock_domain_id,
                       ClockComparisonStatus::SameDomain,
                       check_timestamp_ns,
                       spec.freshness_limit_ns,
                       spec.clock_offset_uncertainty_ns,
                       spec.freshness_uncertainty_limit_ns,
                       std::nullopt,
                       FreshnessOutcome::Unknown,
                       std::nullopt};
  if (spec.source.source_clock_domain_id != spec.check_clock_domain_id) {
    check.clock_comparison_status = ClockComparisonStatus::Incomparable;
    check.unknown_reason = FreshnessUnknownReason::ClockDomainIncomparable;
    return check;
  }
  if (spec.source.source_timestamp_ns > check_timestamp_ns) {
    check.unknown_reason = FreshnessUnknownReason::SourceTimeAfterCheck;
    return check;
  }
  if (!spec.clock_offset_uncertainty_ns.has_value() ||
      !spec.freshness_uncertainty_limit_ns.has_value() ||
      *spec.clock_offset_uncertainty_ns >
          *spec.freshness_uncertainty_limit_ns) {
    check.unknown_reason =
        FreshnessUnknownReason::ClockUncertaintyInsufficient;
    return check;
  }
  check.age_ns = check_timestamp_ns - spec.source.source_timestamp_ns;
  check.outcome = *check.age_ns <= spec.freshness_limit_ns
                      ? FreshnessOutcome::Valid
                      : FreshnessOutcome::Stale;
  return check;
}

}
