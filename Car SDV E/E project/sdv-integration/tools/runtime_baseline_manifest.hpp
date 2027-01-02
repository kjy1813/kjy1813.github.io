#pragma once

#include "runtime_baseline_provenance.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace zonalsdv::sdv::baseline {

struct ManifestCompletion {
  std::string status;
  std::optional<int> exit_code;
  std::string failure;
  std::optional<std::string> result_hash;
  std::string result_hash_status;
  std::optional<std::string> dispatch_result_hash;
  std::string dispatch_result_hash_status;
  std::optional<std::string> pcas_dispatch_result_hash;
  std::string pcas_dispatch_result_hash_status;
  std::optional<std::string> source_samples_hash;
  std::string source_samples_hash_status;
  std::optional<std::string> external_hash;
  std::string external_hash_status;
  std::string end_time;
  const ExecutionResult* execution{};
};

std::string render_normalized_config(const RunBundle& bundle);
std::string render_manifest(const RunBundle& bundle,
                            const ManifestCompletion& completion);

}
