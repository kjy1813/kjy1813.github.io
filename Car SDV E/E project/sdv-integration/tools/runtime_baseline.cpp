#include "sdv/runtime.hpp"

#include "cp02/workload.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <mutex>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

using zonalsdv::common::JobRelease;
using zonalsdv::common::Nanoseconds;
using zonalsdv::common::TaskSpec;
using zonalsdv::common::generate_releases;
using zonalsdv::common::is_valid_run_id;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeCounts;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::ServiceHandler;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::deterministic_cpu_work;

constexpr std::uint64_t nanoseconds_per_millisecond = 1'000'000;
constexpr std::uint64_t maximum_jobs = 100'000;
constexpr std::uint64_t maximum_repetitions = 20;
constexpr std::uint64_t maximum_total_work = 100'000'000;
constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;
constexpr Nanoseconds scheduled_start_lead_ns = 10'000'000;

struct Options {
  std::string run_id;
  std::uint64_t repetitions;
  std::uint64_t jobs;
  std::uint64_t work_iterations;
  std::uint64_t workers;
  std::uint64_t queue_capacity;
  std::uint64_t period_ns;
  std::uint64_t relative_deadline_ns;
  SchedulingPolicy policy;
  bool tracing_enabled;
  std::string csv_output_path;
};

struct CompletionRecord {
  JobRelease release;
  Nanoseconds actual_release_ns;
  std::optional<Nanoseconds> work_start_ns;
  std::optional<Nanoseconds> completion_ns;
  std::optional<Nanoseconds> response_ns;
  std::optional<Nanoseconds> actual_response_ns;
  std::string terminal_status;
  std::uint64_t checksum;
};

struct RunSummary {
  std::string run_id;
  std::uint64_t offered;
  RuntimeCounts runtime_counts;
  std::vector<CompletionRecord> records;
  std::size_t trace_event_count;
  std::uint64_t measured_duration_ns;
  std::uint64_t checksum;
};

bool parse_unsigned(const std::string_view text, std::uint64_t& value) {
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parse_policy(const std::string_view text, SchedulingPolicy& policy) {
  if (text == "fifo") {
    policy = SchedulingPolicy::Fifo;
    return true;
  }
  if (text == "static-priority") {
    policy = SchedulingPolicy::StaticPriority;
    return true;
  }
  if (text == "edf") {
    policy = SchedulingPolicy::EarliestDeadlineFirst;
    return true;
  }
  return false;
}

void print_usage() {
  std::cerr << "Usage: runtime_baseline RUN_ID REPEATS JOBS WORK_ITERATIONS WORKERS "
               "QUEUE_CAPACITY fifo|static-priority|edf on|off PERIOD_NS "
               "RELATIVE_DEADLINE_NS [--csv-output PATH]\n";
}

bool parse_options(const int argc, char** argv, Options& options) {
  std::uint64_t tracing_value = 0;
  if (argc != 11 && argc != 13) return false;
  options.run_id = argv[1];
  if (!parse_unsigned(argv[2], options.repetitions) ||
      !parse_unsigned(argv[3], options.jobs) ||
      !parse_unsigned(argv[4], options.work_iterations) ||
      !parse_unsigned(argv[5], options.workers) ||
      !parse_unsigned(argv[6], options.queue_capacity) ||
      !parse_policy(argv[7], options.policy)) {
    return false;
  }
  if (std::string_view{argv[8]} == "on") {
    tracing_value = 1;
  } else if (std::string_view{argv[8]} != "off") {
    return false;
  }
  options.tracing_enabled = tracing_value != 0;
  if (argc == 13) {
    if (std::string_view{argv[11]} != "--csv-output" || argv[12][0] == '\0') {
      return false;
    }
    options.csv_output_path = argv[12];
  }
  return is_valid_run_id(options.run_id) && options.run_id.size() <= 120 &&
         options.repetitions > 0 && options.repetitions <= maximum_repetitions &&
         options.jobs > 0 && options.jobs <= maximum_jobs &&
         options.work_iterations > 0 && options.work_iterations <= 10'000'000 &&
         options.jobs <= maximum_total_work / options.work_iterations &&
         options.workers > 0 && options.workers <= zonalsdv::sdv::max_worker_count &&
         options.queue_capacity > 0 &&
         options.queue_capacity <= zonalsdv::sdv::max_queue_capacity &&
         parse_unsigned(argv[9], options.period_ns) && options.period_ns > 0 &&
         parse_unsigned(argv[10], options.relative_deadline_ns) &&
         options.relative_deadline_ns > 0 &&
         options.relative_deadline_ns <= options.period_ns &&
         options.period_ns <= maximum_run_duration_ns &&
         (options.jobs - 1) <= maximum_run_duration_ns / options.period_ns;
}

std::uint64_t monotonic_now_ns() {
  const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

std::chrono::steady_clock::time_point to_time_point(const Nanoseconds timestamp_ns) {
  return std::chrono::steady_clock::time_point{
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::nanoseconds{static_cast<std::int64_t>(timestamp_ns)})};
}

std::uint64_t percentile(const std::vector<std::uint64_t>& sorted_values,
                         const std::size_t percentage) {
  const auto index = (sorted_values.size() - 1) * percentage / 100;
  return sorted_values[index];
}

std::optional<RunSummary> run_repetition(const Options& options,
                                         const std::uint64_t repetition) {
  auto run_id = options.run_id + "-r" + std::to_string(repetition + 1);
  if (!is_valid_run_id(run_id)) return std::nullopt;

  const auto start_ns = monotonic_now_ns();
  if (scheduled_start_lead_ns > std::numeric_limits<std::uint64_t>::max() - start_ns) {
    return std::nullopt;
  }
  const auto run_origin_ns = start_ns + scheduled_start_lead_ns;
  const TaskSpec task{"synthetic-cpu", options.period_ns,
                      options.relative_deadline_ns, 0, std::nullopt};
  const auto release_result = generate_releases(task, run_id, run_origin_ns,
                                                options.jobs);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&release_result);
  if (releases == nullptr) return std::nullopt;

  RuntimeOptions runtime_options;
  runtime_options.worker_count = static_cast<std::size_t>(options.workers);
  runtime_options.queue_capacity = static_cast<std::size_t>(options.queue_capacity);
  runtime_options.policy = options.policy;
  runtime_options.tracing_enabled = options.tracing_enabled;
  runtime_options.trace_capacity =
      std::min<std::size_t>(static_cast<std::size_t>(options.jobs) * 3, 100'000);
  VehicleServiceFramework runtime(runtime_options);

  std::vector<std::optional<CompletionRecord>> records(
      static_cast<std::size_t>(options.jobs));
  std::mutex records_mutex;
  const ServiceHandler handler = [&](const RuntimeRequest& request) {
    const auto work_start_ns = monotonic_now_ns();
    const auto checksum = deterministic_cpu_work(
        options.work_iterations, request.release.id.sequence + repetition + 1);
    const auto completion_ns = monotonic_now_ns();
    const auto response_ns = completion_ns - request.release.release_ns;
    const auto actual_response_ns = completion_ns - request.actual_release_ns;
    const auto terminal_status = completion_ns <= request.release.deadline_ns
                                     ? "COMPLETED_ON_TIME"
                                     : "LATE";
    const auto index = static_cast<std::size_t>(request.release.id.sequence);
    std::lock_guard lock(records_mutex);
    records[index] = CompletionRecord{request.release,
                                      request.actual_release_ns,
                                      work_start_ns,
                                      completion_ns,
                                      response_ns,
                                      actual_response_ns,
                                      terminal_status,
                                      checksum};
  };
  if (!runtime.register_service("cpu", handler) || !runtime.start()) {
    return std::nullopt;
  }

  for (const auto& release : *releases) {
    std::this_thread::sleep_until(to_time_point(release.release_ns));
    const auto actual_release_ns = monotonic_now_ns();
    const auto dispatch_result = runtime.dispatch(
        "cpu", RuntimeRequest{release, actual_release_ns,
                              static_cast<std::int32_t>(release.id.sequence % 3)});
    if (dispatch_result == DispatchResult::Accepted) continue;
    if (dispatch_result != DispatchResult::QueueFull) {
      runtime.stop();
      return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(release.id.sequence);
    std::lock_guard lock(records_mutex);
    records[index] = CompletionRecord{release,
                                      actual_release_ns,
                                      std::nullopt,
                                      std::nullopt,
                                      std::nullopt,
                                      std::nullopt,
                                      "DROPPED_QUEUE_FULL",
                                      0};
  }

  if (!runtime.wait_idle(std::chrono::seconds{60})) {
    runtime.stop();
    return std::nullopt;
  }
  runtime.stop();
  const auto end_ns = monotonic_now_ns();
  const auto elapsed_ns = end_ns - start_ns;
  if (elapsed_ns == 0) return std::nullopt;

  std::vector<CompletionRecord> completed_records;
  completed_records.reserve(static_cast<std::size_t>(options.jobs));
  std::uint64_t checksum = 0;
  for (auto& record : records) {
    if (!record.has_value()) return std::nullopt;
    checksum ^= record->checksum;
    completed_records.push_back(std::move(*record));
  }
  const auto runtime_counts = runtime.counts();
  return RunSummary{std::move(run_id), options.jobs, runtime_counts,
                    std::move(completed_records), runtime.trace_snapshot().size(),
                    elapsed_ns, checksum};
}

void print_summary(const RunSummary& summary, const bool tracing_enabled) {
  std::vector<std::uint64_t> responses;
  std::vector<std::uint64_t> actual_responses;
  std::vector<std::uint64_t> cpu_work_durations;
  std::vector<std::uint64_t> release_lateness;
  responses.reserve(summary.records.size());
  actual_responses.reserve(summary.records.size());
  cpu_work_durations.reserve(summary.records.size());
  release_lateness.reserve(summary.records.size());
  for (const auto& record : summary.records) {
    if (record.response_ns.has_value()) responses.push_back(*record.response_ns);
    if (record.actual_response_ns.has_value()) {
      actual_responses.push_back(*record.actual_response_ns);
    }
    if (record.work_start_ns.has_value() && record.completion_ns.has_value()) {
      cpu_work_durations.push_back(*record.completion_ns - *record.work_start_ns);
    }
    release_lateness.push_back(record.actual_release_ns - record.release.release_ns);
  }
  if (!responses.empty()) std::sort(responses.begin(), responses.end());
  if (!actual_responses.empty()) std::sort(actual_responses.begin(), actual_responses.end());
  if (!cpu_work_durations.empty()) std::sort(cpu_work_durations.begin(), cpu_work_durations.end());
  if (!release_lateness.empty()) std::sort(release_lateness.begin(), release_lateness.end());
  const auto& counts = summary.runtime_counts;
  const auto deadline_misses = counts.deadline_miss_count;
  const auto measured_seconds =
      static_cast<double>(summary.measured_duration_ns) / 1'000'000'000.0;
  std::cerr << "evidence_class=MEASURED_CPU_WORKLOAD_MULTIWORKER\n"
            << "run_id=" << summary.run_id << "\noffered_count=" << summary.offered
            << "\ncompleted_on_time_count=" << counts.completed_on_time
            << "\nlate_count=" << counts.late
            << "\ndropped_queue_full_count=" << counts.queue_full
            << "\nexpired_before_work_count=" << counts.expired_before_work
            << "\nexpired_after_work_count=" << counts.expired_after_work
            << "\nhandler_failure_count=" << counts.handler_failures
            << "\ndeadline_miss_count=" << deadline_misses
            << "\ndeadline_miss_rate="
            << static_cast<double>(deadline_misses) /
                   static_cast<double>(summary.offered)
            << "\nresponse_sample_count=" << responses.size();
  if (!responses.empty()) {
    std::cerr << "\nresponse_ns_p50=" << percentile(responses, 50)
              << "\nresponse_ns_p95=" << percentile(responses, 95)
              << "\nresponse_ns_p99=" << percentile(responses, 99)
              << "\nresponse_ns_max_observed=" << responses.back();
  }
  std::cerr << "\nactual_response_sample_count=" << actual_responses.size();
  if (!actual_responses.empty()) {
    std::cerr << "\nactual_response_ns_p50=" << percentile(actual_responses, 50)
              << "\nactual_response_ns_p95=" << percentile(actual_responses, 95)
              << "\nactual_response_ns_p99=" << percentile(actual_responses, 99)
              << "\nactual_response_ns_max_observed=" << actual_responses.back();
  }
  std::cerr << "\ncpu_work_sample_count=" << cpu_work_durations.size();
  if (!cpu_work_durations.empty()) {
    std::cerr << "\ncpu_work_ns_p50=" << percentile(cpu_work_durations, 50)
              << "\ncpu_work_ns_p95=" << percentile(cpu_work_durations, 95)
              << "\ncpu_work_ns_p99=" << percentile(cpu_work_durations, 99)
              << "\ncpu_work_ns_max_observed=" << cpu_work_durations.back();
  }
  std::cerr << "\nrelease_lateness_ns_p50=" << percentile(release_lateness, 50)
            << "\nrelease_lateness_ns_p95=" << percentile(release_lateness, 95)
            << "\nrelease_lateness_ns_p99=" << percentile(release_lateness, 99)
            << "\nrelease_lateness_ns_max_observed=" << release_lateness.back()
            << "\nmeasured_duration_ns=" << summary.measured_duration_ns
            << "\ncompleted_jobs_per_second="
            << static_cast<double>(counts.completed_on_time + counts.late) /
                   measured_seconds
            << "\ntrace_mode=" << (tracing_enabled ? "on" : "off")
            << "\nscheduled_start_lead_ns=" << scheduled_start_lead_ns
            << "\ntrace_event_count=" << summary.trace_event_count
            << "\ntrace_loss_count=" << counts.trace_dropped
            << "\nchecksum=" << summary.checksum
            << "\nlimitations=single-host virtual service; deterministic synthetic CPU loop; not calibrated application cost or hard-real-time evidence\n";
}

int run(const Options& options, std::ostream& csv_output) {
  csv_output << "run_id,task_id,sequence,release_ns,actual_release_ns,release_lateness_ns,work_start_ns,deadline_ns,completion_ns,response_ns,actual_response_ns,cpu_work_ns,terminal_status,checksum\n";
  for (std::uint64_t repetition = 0; repetition < options.repetitions; ++repetition) {
    const auto summary = run_repetition(options, repetition);
    if (!summary.has_value()) {
      std::cerr << "runtime baseline failed to configure, dispatch or drain a run\n";
      return 2;
    }
    for (const auto& record : summary->records) {
      csv_output << summary->run_id << ',' << record.release.id.task_id << ','
                 << record.release.id.sequence << ',' << record.release.release_ns << ','
                 << record.actual_release_ns << ','
                 << record.actual_release_ns - record.release.release_ns << ',';
      if (record.work_start_ns.has_value()) csv_output << *record.work_start_ns;
      csv_output << ',' << record.release.deadline_ns << ',';
      if (record.completion_ns.has_value()) csv_output << *record.completion_ns;
      csv_output << ',';
      if (record.response_ns.has_value()) csv_output << *record.response_ns;
      csv_output << ',';
      if (record.actual_response_ns.has_value()) csv_output << *record.actual_response_ns;
      csv_output << ',';
      if (record.work_start_ns.has_value() && record.completion_ns.has_value()) {
        csv_output << *record.completion_ns - *record.work_start_ns;
      }
      csv_output << ',' << record.terminal_status << ',' << record.checksum << '\n';
      if (!csv_output) {
        std::cerr << "CSV output write failed\n";
        return 2;
      }
    }
    print_summary(*summary, options.tracing_enabled);
  }
  csv_output.flush();
  if (!csv_output) {
    std::cerr << "CSV output flush failed\n";
    return 2;
  }
  return 0;
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage();
    return 0;
  }
  Options options{};
  if (!parse_options(argc, argv, options)) {
    print_usage();
    return 2;
  }
  std::ofstream csv_file;
  std::ostream* csv_output = &std::cout;
  if (!options.csv_output_path.empty()) {
    csv_file.open(options.csv_output_path, std::ios::out | std::ios::trunc);
    if (!csv_file.is_open()) {
      std::cerr << "unable to open CSV output path\n";
      return 2;
    }
    csv_output = &csv_file;
  }
  return run(options, *csv_output);
}
