#pragma once

#include "runtime_baseline_internal.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zonalsdv::sdv::baseline {

struct RunBundle {
  Options options;
  std::vector<std::string> argv;
  std::string directory_path;
  std::string manifest_path;
  std::string config_path;
  std::string result_path;
  std::string dispatch_result_path;
  std::string pcas_dispatch_result_path;
  std::string source_samples_path;
  std::optional<std::string> config_sha256;
  std::string config_checksum_status;
  std::string start_time_utc;
  std::string os;
  std::string kernel;
  std::string architecture;
  std::string affinity_cpu_list;
  std::uint64_t clock_resolution_ns{};
};

std::optional<RunBundle> initialize_run_bundle(
    const Options& options, const std::vector<std::string>& argv,
    std::string& error);
bool finalize_run_bundle(const RunBundle& bundle,
                         const ExecutionResult& execution,
                         std::string& error);

}
