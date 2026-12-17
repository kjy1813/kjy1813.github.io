#pragma once

#include "ee/mapping.hpp"

#include <cstdint>
#include <limits>

namespace zonalsdv::ee::detail {

inline void saturating_add(std::uint64_t& target, const std::uint64_t value) {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  target = value > maximum - target ? maximum : target + value;
}

inline bool saturating_add_with_overflow(std::uint64_t& target,
                                         const std::uint64_t value) {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  if (value > maximum - target) {
    target = maximum;
    return true;
  }
  target += value;
  return false;
}

inline std::uint64_t ceil_divide(const std::uint64_t numerator,
                                 const std::uint64_t denominator) {
  return numerator / denominator + (numerator % denominator != 0 ? 1 : 0);
}

inline std::uint64_t scaled_fraction_ceil(const std::uint64_t numerator,
                                          const std::uint64_t denominator) {
  std::uint64_t quotient = 0;
  std::uint64_t remainder = 0;
  for (int bit = 63; bit >= 0; --bit) {
    quotient *= 2;
    if (remainder >= denominator - remainder) {
      remainder -= denominator - remainder;
      ++quotient;
    } else {
      remainder += remainder;
    }
    if (((mapping_cost_scale_ppm >> bit) & 1U) == 0) continue;
    if (remainder >= denominator - numerator) {
      remainder -= denominator - numerator;
      ++quotient;
    } else {
      remainder += numerator;
    }
  }
  return quotient + (remainder != 0 ? 1 : 0);
}

inline std::uint64_t normalized_ratio(const std::uint64_t numerator,
                                      const std::uint64_t denominator) {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  if (denominator == 0) return numerator == 0 ? 0 : maximum;
  const auto whole = numerator / denominator;
  if (whole > maximum / mapping_cost_scale_ppm) return maximum;
  const auto scaled_whole = whole * mapping_cost_scale_ppm;
  const auto fraction =
      scaled_fraction_ceil(numerator % denominator, denominator);
  return fraction > maximum - scaled_whole ? maximum
                                           : scaled_whole + fraction;
}

inline std::optional<std::int64_t> signed_headroom(
    const std::uint64_t capacity, const std::uint64_t observed,
    const bool observed_overflow) {
  if (observed_overflow) return std::nullopt;
  const auto signed_maximum =
      static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
  if (capacity >= observed) {
    const auto difference = capacity - observed;
    if (difference > signed_maximum) return std::nullopt;
    return static_cast<std::int64_t>(difference);
  }
  const auto difference = observed - capacity;
  if (difference > signed_maximum) return std::nullopt;
  return -static_cast<std::int64_t>(difference);
}

inline CapacityMetric make_capacity_metric(const std::uint64_t observed,
                                           const std::uint64_t capacity,
                                           const bool observed_overflow) {
  const auto utilization = normalized_ratio(observed, capacity);
  return {observed,
          capacity,
          utilization,
          observed_overflow,
          signed_headroom(capacity, observed, observed_overflow),
          capacity == 0
              ? std::nullopt
              : signed_headroom(mapping_cost_scale_ppm, utilization,
                                observed_overflow)};
}

}
