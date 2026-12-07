#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace rtmlir::experiments {

enum class TrialPolicy {
  fifo_unsliced,
  host_priority_unsliced,
  cuda_priority_unsliced,
  fixed_sliced16,
};

struct TrialConfig final {
  int low_m;
  int low_n;
  int low_k;
  std::uint64_t hp_release_delay_us;
};

struct TrialSpec final {
  TrialPolicy policy;
  int repetition;
  TrialConfig config;
  bool capture_trace{};
};

struct TrialTraceEvent final {
  std::uint64_t host_elapsed_us;
  std::string_view event_name;
  std::uint64_t request_id;
  std::uint64_t slice_index;
};

struct TrialResult final {
  TrialSpec spec;
  std::uint64_t hp_release_us;
  std::uint64_t hp_admit_us;
  std::uint64_t hp_dispatch_us;
  std::uint64_t hp_complete_us;
  std::uint64_t hp_response_us;
  std::uint64_t low_complete_us;
  float gpu_stream_span_ms;
  std::vector<TrialTraceEvent> trace_events;
};

[[nodiscard]] bool run_host_trial(TrialSpec spec, TrialResult& result);
[[nodiscard]] bool run_priority_stream_trial(TrialSpec spec,
                                             TrialResult& result);
[[nodiscard]] const char* trial_policy_name(TrialPolicy policy) noexcept;

}
