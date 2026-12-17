#pragma once

#include <cstdint>
#include <string>

namespace zonalsdv::common::tools {

struct RealtimeBaselineOptions {
  std::string run_id;
  std::uint64_t duration_ms{};
  std::uint64_t work_iterations{};
  std::uint64_t seed{};
};

int run_realtime_baseline(const RealtimeBaselineOptions& options);

}
