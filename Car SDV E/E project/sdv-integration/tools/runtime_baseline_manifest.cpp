#include "runtime_baseline_manifest.hpp"

#include "runtime_baseline_build_provenance.hpp"

#include <iomanip>
#include <sstream>

namespace zonalsdv::sdv::baseline {
namespace {

std::string json_string(const std::string_view value) {
  std::ostringstream output;
  output << '"';
  for (const unsigned char byte : value) {
    switch (byte) {
      case '"': output << "\\\""; break;
      case '\\': output << "\\\\"; break;
      case '\b': output << "\\b"; break;
      case '\f': output << "\\f"; break;
      case '\n': output << "\\n"; break;
      case '\r': output << "\\r"; break;
      case '\t': output << "\\t"; break;
      default:
        if (byte < 0x20 || byte >= 0x80) {
          output << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                 << static_cast<unsigned int>(byte) << std::dec;
        } else {
          output << static_cast<char>(byte);
        }
    }
  }
  output << '"';
  return output.str();
}

std::string policy_name(const SchedulingPolicy policy) {
  switch (policy) {
    case SchedulingPolicy::Fifo: return "fifo";
    case SchedulingPolicy::StaticPriority: return "static-priority";
    case SchedulingPolicy::EarliestDeadlineFirst: return "edf";
  }
  return "UNKNOWN";
}

std::string render_argv(const std::vector<std::string>& argv) {
  std::ostringstream output;
  for (std::size_t index = 0; index < argv.size(); ++index) {
    if (index != 0) output << ", ";
    output << json_string(argv[index]);
  }
  return output.str();
}

std::string render_argv_hex(const std::vector<std::string>& argv) {
  std::ostringstream output;
  for (std::size_t index = 0; index < argv.size(); ++index) {
    if (index != 0) output << ", ";
    output << '"' << std::hex << std::setfill('0');
    for (const unsigned char byte : argv[index]) {
      output << std::setw(2) << static_cast<unsigned int>(byte);
    }
    output << std::dec << '"';
  }
  return output.str();
}

std::string optional_json_string(const std::string& value) {
  return value.empty() ? "null" : json_string(value);
}

std::string trace_collection_status(const ExecutionResult* execution) {
  if (execution == nullptr) return "PENDING";
  switch (execution->trace_collection_status) {
    case TraceCollectionStatus::NotStarted: return "NOT_STARTED";
    case TraceCollectionStatus::Partial: return "PARTIAL";
    case TraceCollectionStatus::Complete: return "COMPLETE";
  }
  return "UNKNOWN";
}

}

std::string render_normalized_config(const RunBundle& bundle) {
  const auto& options = bundle.options;
  std::ostringstream output;
  output << "{\n"
         << "  \"run_id\": " << json_string(options.run_id) << ",\n"
         << "  \"repetitions\": " << options.repetitions << ",\n"
         << "  \"jobs\": " << options.jobs << ",\n"
         << "  \"work_iterations\": " << options.work_iterations << ",\n"
         << "  \"workers\": " << options.workers << ",\n"
         << "  \"queue_capacity\": " << options.queue_capacity << ",\n"
         << "  \"policy\": " << json_string(policy_name(options.policy)) << ",\n"
         << "  \"seed\": " << options.seed << ",\n"
         << "  \"seed_rule\": \"base seed + job sequence + repetition + 1\",\n"
         << "  \"workload\": \"deterministic synthetic CPU loop\",\n"
         << "  \"period_ns\": " << options.period_ns << ",\n"
         << "  \"relative_deadline_ns\": " << options.relative_deadline_ns << ",\n"
         << "  \"affinity_mode\": \"inherited; not changed by runtime_baseline\",\n"
         << "  \"observed_cpu_list\": " << json_string(bundle.affinity_cpu_list) << ",\n"
         << "  \"tracing_enabled\": " << (options.tracing_enabled ? "true" : "false") << ",\n"
         << "  \"csv_output_path\": " << optional_json_string(options.csv_output_path) << ",\n"
         << "  \"bundle_output_path\": " << json_string(bundle.directory_path) << "\n"
         << '}';
  return output.str();
}

std::string render_manifest(const RunBundle& bundle,
                            const ManifestCompletion& completion) {
  const auto& options = bundle.options;
  const auto normalized_config = render_normalized_config(bundle);
  const auto trace_status = trace_collection_status(completion.execution);
  std::ostringstream output;
  output << "{\n"
         << "  \"schema_version\": 1,\n"
         << "  \"template\": false,\n"
         << "  \"run_id\": " << json_string(options.run_id) << ",\n"
         << "  \"status\": " << json_string(completion.status) << ",\n"
         << "  \"exit_code\": ";
  if (completion.exit_code.has_value()) output << *completion.exit_code;
  else output << "null";
  output << ",\n  \"start_time_utc\": " << json_string(bundle.start_time_utc)
         << ",\n  \"end_time_utc\": "
         << (completion.end_time.empty() ? "null" : json_string(completion.end_time))
         << ",\n  \"evidence_class\": \"MEASURED_SYNTHETIC_CPU_WORKLOAD\",\n"
         << "  \"invocation\": {\n"
         << "    \"argv\": [" << render_argv(bundle.argv) << "],\n"
         << "    \"argv_hex\": [" << render_argv_hex(bundle.argv) << "]\n"
         << "  },\n"
         << "  \"normalized_config\": " << normalized_config << ",\n"
         << "  \"normalized_config_path\": " << json_string(bundle.config_path) << ",\n"
         << "  \"normalized_config_sha256\": "
         << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null") << ",\n"
         << "  \"normalized_config_checksum_status\": "
         << json_string(bundle.config_checksum_status) << ",\n"
         << "  \"source_commit\": " << json_string(build_provenance::source_commit) << ",\n"
         << "  \"source_dirty\": " << build_provenance::source_dirty_json << ",\n"
         << "  \"source_capture_time_utc\": " << json_string(build_provenance::source_capture_time_utc) << ",\n"
         << "  \"source_capture_method\": \"CMake configure-time git observation; not a runtime-tree observation\",\n"
         << "  \"os\": " << json_string(bundle.os) << ",\n"
         << "  \"kernel\": " << json_string(bundle.kernel) << ",\n"
         << "  \"toolchain\": " << json_string(std::string{build_provenance::compiler_id} + " " + build_provenance::compiler_version) << ",\n"
         << "  \"build\": " << json_string(std::string{"C++17; "} + build_provenance::cmake_generator + "; " + build_provenance::build_type) << ",\n"
         << "  \"seed\": " << options.seed << ",\n"
         << "  \"repetition\": " << options.repetitions << ",\n"
         << "  \"clock_source\": \"CLOCK_MONOTONIC\",\n"
         << "  \"clock_resolution_ns\": " << bundle.clock_resolution_ns << ",\n"
         << "  \"clock_uncertainty_ns\": null,\n"
         << "  \"power_mode\": \"UNKNOWN\",\n"
         << "  \"thermal_summary\": \"UNKNOWN\",\n"
         << "  \"trace_event_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->trace_event_count;
  } else output << "null";
  output << ",\n  \"trace_loss_count\": ";
  if (completion.execution != nullptr &&
      completion.execution->trace_collection_status != TraceCollectionStatus::NotStarted) {
    output << completion.execution->trace_loss_count;
  } else output << "null";
  output << ",\n  \"trace_collection_status\": " << json_string(trace_status) << ",\n"
         << "  \"outputs\": {\n"
         << "    \"bundle_path\": " << json_string(bundle.directory_path) << ",\n"
         << "    \"manifest_path\": " << json_string(bundle.manifest_path) << ",\n"
         << "    \"config\": {\"path\": " << json_string(bundle.config_path)
         << ", \"sha256\": " << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null")
         << ", \"checksum_status\": " << json_string(bundle.config_checksum_status) << "},\n"
         << "    \"result\": {\"path\": " << json_string(bundle.result_path)
         << ", \"sha256\": " << (completion.result_hash ? json_string(*completion.result_hash) : "null")
         << ", \"checksum_status\": " << json_string(completion.result_hash_status) << "},\n"
         << "    \"requested_csv_path\": " << optional_json_string(options.csv_output_path) << ",\n"
         << "    \"requested_csv_sha256\": " << (completion.external_hash ? json_string(*completion.external_hash) : "null") << ",\n"
         << "    \"requested_csv_checksum_status\": " << json_string(completion.external_hash_status) << "\n"
         << "  },\n  \"artifacts\": [\n"
         << "    {\"path\": " << json_string(bundle.config_path)
         << ", \"sha256\": " << (bundle.config_sha256 ? json_string(*bundle.config_sha256) : "null")
         << ", \"checksum_status\": " << json_string(bundle.config_checksum_status) << "},\n"
         << "    {\"path\": " << json_string(bundle.result_path)
         << ", \"sha256\": " << (completion.result_hash ? json_string(*completion.result_hash) : "null")
         << ", \"checksum_status\": " << json_string(completion.result_hash_status) << "}\n"
         << "  ],\n  \"failure\": "
         << (completion.failure.empty() ? "null" : json_string(completion.failure)) << ",\n"
         << "  \"limitations\": [\n"
         << "    \"Synthetic CPU-loop work is not calibrated application work or hard-real-time evidence\",\n"
         << "    \"Clock uncertainty, power mode, and thermal state are UNKNOWN\",\n"
         << "    \"manifest.json is excluded from artifact hashing because it contains artifact digest fields\"\n"
         << "  ]\n}\n";
  return output.str();
}

}
