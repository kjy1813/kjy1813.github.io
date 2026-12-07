#pragma once

#include <cstdint>

namespace rtmlir::experiments {

inline constexpr std::uint64_t high_release_delay_us = 20;

enum class TrialPolicy {
  fifo_unsliced,
  host_priority_unsliced,
  cuda_priority_unsliced,
  fixed_sliced16,
};

struct TrialResult final {
  int repetition;
  TrialPolicy policy;
  std::uint64_t hp_release_us;
  std::uint64_t hp_admit_us;
  std::uint64_t hp_dispatch_us;
  std::uint64_t hp_complete_us;
  std::uint64_t hp_response_us;
  std::uint64_t low_complete_us;
  float gpu_stream_span_ms;
};

[[nodiscard]] bool run_host_trial(TrialPolicy policy, int repetition,
                                  TrialResult& result);
[[nodiscard]] bool run_priority_stream_trial(int repetition,
                                             TrialResult& result);
[[nodiscard]] const char* trial_policy_name(TrialPolicy policy) noexcept;

}
