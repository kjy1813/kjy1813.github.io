#pragma once

#include <cstdint>

namespace rtmlir::experiments {

inline constexpr std::uint64_t high_release_delay_us = 20;

struct TrialResult final {
  int repetition;
  bool sliced;
  std::uint64_t hp_release_us;
  std::uint64_t hp_admit_us;
  std::uint64_t hp_dispatch_us;
  std::uint64_t hp_complete_us;
  std::uint64_t hp_response_us;
  std::uint64_t low_complete_us;
  float gpu_stream_span_ms;
};

[[nodiscard]] bool run_trial(bool sliced, int repetition,
                             TrialResult& result);

}
