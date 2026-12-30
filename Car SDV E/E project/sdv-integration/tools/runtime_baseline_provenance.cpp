#include "runtime_baseline_provenance.hpp"

#include "runtime_baseline_manifest.hpp"
#include "runtime_baseline_provenance_internal.hpp"

#include <chrono>
#include <filesystem>
#include <unistd.h>

namespace zonalsdv::sdv::baseline {
namespace {

std::string checksum_status(const std::optional<std::string>& checksum,
                            const std::string& unavailable_reason) {
  return checksum ? "AVAILABLE" : "UNAVAILABLE: " + unavailable_reason;
}

}

std::optional<RunBundle> initialize_run_bundle(
    const Options& options, const std::vector<std::string>& argv,
    std::string& error) {
  RunBundle bundle;
  bundle.options = options;
  bundle.argv = argv;
  bundle.start_time_utc = provenance::utc_timestamp();

  std::filesystem::path path;
  if (options.bundle_output_path.empty()) {
    const auto unique_value = std::chrono::steady_clock::now()
                                  .time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           "zonalsdv-runtime-baseline" /
           (options.run_id + "-" + provenance::compact_utc_timestamp() + "-" +
            std::to_string(getpid()) + "-" + std::to_string(unique_value));
  } else {
    path = options.bundle_output_path;
  }
  std::error_code path_error;
  path = std::filesystem::absolute(path, path_error);
  if (path_error) {
    error = "unable to resolve run bundle path: " + path_error.message();
    return std::nullopt;
  }

  bundle.directory_path = path.string();
  bundle.manifest_path = (path / "manifest.json").string();
  bundle.config_path = (path / "config.json").string();
  bundle.result_path = (path / "result.csv").string();
  bundle.dispatch_result_path = (path / "decisions.csv").string();
  bundle.pcas_dispatch_result_path = (path / "decisions.pcas.v2.csv").string();
  bundle.source_samples_path = (path / "source_samples.csv").string();
  if (!provenance::create_bundle_directory(bundle.directory_path, error)) {
    return std::nullopt;
  }

  const auto platform = provenance::capture_platform();
  bundle.os = platform.os;
  bundle.kernel = platform.kernel;
  bundle.architecture = platform.architecture;
  bundle.affinity_cpu_list = platform.affinity_cpu_list;
  bundle.clock_resolution_ns = platform.clock_resolution_ns;

  const auto normalized_config = render_normalized_config(bundle) + '\n';
  if (!provenance::write_atomically(bundle.config_path, normalized_config,
                                    error)) {
    return std::nullopt;
  }
  std::string config_hash_reason;
  bundle.config_sha256 =
      provenance::sha256_file(bundle.config_path, config_hash_reason);
  bundle.config_checksum_status =
      checksum_status(bundle.config_sha256, config_hash_reason);

  const ManifestCompletion running{
       "RUNNING", std::nullopt, {}, std::nullopt, "PENDING", std::nullopt,
       "PENDING", std::nullopt, "PENDING", std::nullopt, "PENDING",
       std::nullopt,
       options.csv_output_path.empty() ? "NOT_REQUESTED" : "PENDING", {},
       nullptr};
  const auto manifest = render_manifest(bundle, running);
  if (!provenance::write_atomically(bundle.manifest_path, manifest, error)) {
    return std::nullopt;
  }
  return bundle;
}

bool finalize_run_bundle(const RunBundle& bundle,
                         const ExecutionResult& execution,
                         std::string& error) {
  std::string result_hash_reason;
  std::optional<std::string> result_hash;
  if (std::filesystem::exists(bundle.result_path)) {
    result_hash = provenance::sha256_file(bundle.result_path,
                                          result_hash_reason);
  } else {
    result_hash_reason = "artifact was not created";
  }

  std::optional<std::string> external_hash;
  std::string external_hash_reason;
  if (!bundle.options.csv_output_path.empty()) {
    if (std::filesystem::exists(bundle.options.csv_output_path)) {
      external_hash = provenance::sha256_file(
          bundle.options.csv_output_path, external_hash_reason);
    } else {
      external_hash_reason = "artifact was not created";
    }
  }

  std::string dispatch_result_hash_reason;
  std::optional<std::string> dispatch_result_hash;
  if (std::filesystem::exists(bundle.dispatch_result_path)) {
    dispatch_result_hash = provenance::sha256_file(
        bundle.dispatch_result_path, dispatch_result_hash_reason);
  } else {
    dispatch_result_hash_reason = "artifact was not created";
  }

  std::string source_samples_hash_reason;
  std::optional<std::string> source_samples_hash;
  if (std::filesystem::exists(bundle.source_samples_path)) {
    source_samples_hash = provenance::sha256_file(
        bundle.source_samples_path, source_samples_hash_reason);
  } else {
    source_samples_hash_reason = "artifact was not created";
  }

  std::string pcas_dispatch_result_hash_reason;
  std::optional<std::string> pcas_dispatch_result_hash;
  if (std::filesystem::exists(bundle.pcas_dispatch_result_path)) {
    pcas_dispatch_result_hash = provenance::sha256_file(
        bundle.pcas_dispatch_result_path, pcas_dispatch_result_hash_reason);
  } else {
    pcas_dispatch_result_hash_reason = "artifact was not created";
  }

  const ManifestCompletion completed{
      execution.exit_code == 0 ? "PASS" : "FAIL",
      execution.exit_code,
      execution.failure,
      result_hash,
      checksum_status(result_hash, result_hash_reason),
       dispatch_result_hash,
       checksum_status(dispatch_result_hash, dispatch_result_hash_reason),
       pcas_dispatch_result_hash,
       checksum_status(pcas_dispatch_result_hash, pcas_dispatch_result_hash_reason),
       source_samples_hash,
      checksum_status(source_samples_hash, source_samples_hash_reason),
      external_hash,
      bundle.options.csv_output_path.empty()
          ? std::string{"NOT_REQUESTED"}
          : checksum_status(external_hash, external_hash_reason),
      provenance::utc_timestamp(),
      &execution};
  return provenance::write_atomically(bundle.manifest_path,
                                      render_manifest(bundle, completed), error);
}

}
