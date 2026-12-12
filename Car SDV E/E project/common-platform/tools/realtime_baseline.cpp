#include "cp02/workload.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

using zonalsdv::common::Accounting;
using zonalsdv::common::JobRelease;
using zonalsdv::common::Nanoseconds;
using zonalsdv::common::ReleaseCount;
using zonalsdv::common::TaskSpec;
using zonalsdv::common::TerminalOutcome;
using zonalsdv::common::TerminalReason;
using zonalsdv::common::TerminalStatus;
using zonalsdv::common::account_terminal_outcomes;
using zonalsdv::common::classify_completion;
using zonalsdv::common::generate_releases;

constexpr Nanoseconds nanoseconds_per_millisecond = 1'000'000;
constexpr ReleaseCount maximum_jobs = 1'000'000;
constexpr std::uint64_t maximum_total_work_iterations = 100'000'000;

struct Options {
  std::string run_id;
  std::uint64_t duration_ms{};
  std::uint64_t work_iterations{};
  std::uint64_t seed{};
};

struct Measurement {
  JobRelease release;
  Nanoseconds actual_release_ns;
  Nanoseconds work_completion_ns;
  TerminalStatus status;
  std::uint64_t checksum;
};

std::optional<Nanoseconds> monotonic_now() {
  timespec timestamp{};
  if (clock_gettime(CLOCK_MONOTONIC, &timestamp) != 0 || timestamp.tv_sec < 0 ||
      timestamp.tv_nsec < 0) {
    return std::nullopt;
  }
  return static_cast<Nanoseconds>(timestamp.tv_sec) * 1'000'000'000ULL +
         static_cast<Nanoseconds>(timestamp.tv_nsec);
}

bool parse_unsigned(const std::string_view value, std::uint64_t& parsed) {
  const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
  return result.ec == std::errc{} && result.ptr == value.data() + value.size();
}

bool valid_run_id(const std::string& run_id) {
  return !run_id.empty() &&
         std::all_of(run_id.begin(), run_id.end(), [](const unsigned char character) {
           return (character >= 'a' && character <= 'z') ||
                  (character >= 'A' && character <= 'Z') ||
                  (character >= '0' && character <= '9') || character == '-' ||
                  character == '_';
         });
}

void print_usage() {
  std::cerr << "Usage: realtime_baseline RUN_ID DURATION_MS WORK_ITERATIONS SEED\n";
}

bool parse_options(const int argc, char** argv, Options& options) {
  if (argc != 5) return false;
  options.run_id = argv[1];
  return valid_run_id(options.run_id) &&
         parse_unsigned(argv[2], options.duration_ms) && options.duration_ms > 0 &&
         options.duration_ms <= UINT64_MAX / nanoseconds_per_millisecond &&
         parse_unsigned(argv[3], options.work_iterations) &&
         options.work_iterations <= 10'000'000 &&
         parse_unsigned(argv[4], options.seed);
}

bool wait_until(const Nanoseconds target_ns) {
  const timespec target{static_cast<time_t>(target_ns / 1'000'000'000ULL),
                        static_cast<long>(target_ns % 1'000'000'000ULL)};
  int result = 0;
  do {
    result = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, nullptr);
  } while (result == EINTR);
  return result == 0;
}

std::uint64_t execute_synthetic_cpu_work(const std::uint64_t iterations,
                                         const std::uint64_t seed,
                                         const ReleaseCount sequence) {
  auto state = seed ^ (sequence + 0x9e3779b97f4a7c15ULL);
  for (std::uint64_t index = 0; index < iterations; ++index) {
    state = state * 6'364'136'223'846'793'005ULL + index + 1;
  }
  return state;
}

Nanoseconds percentile(const std::vector<Nanoseconds>& sorted_values,
                       const std::size_t numerator,
                       const std::size_t denominator) {
  return sorted_values[(sorted_values.size() - 1) * numerator / denominator];
}

const char* status_name(const TerminalStatus status) {
  switch (status) {
    case TerminalStatus::CompletedOnTime: return "COMPLETED_ON_TIME";
    case TerminalStatus::Late: return "LATE";
    case TerminalStatus::Dropped: return "DROPPED";
    case TerminalStatus::Expired: return "EXPIRED";
    case TerminalStatus::UnfinishedAfterDrain: return "UNFINISHED_AFTER_DRAIN";
    default: return "INVALID";
  }
}

int run(const Options& options) {
  const auto duration_ns = options.duration_ms * nanoseconds_per_millisecond;
  std::uint64_t total_work_iterations = 0;
  const std::array<TaskSpec, 6> tasks{{
      {"simulated-control", 10'000'000, 10'000'000, 0, std::nullopt},
      {"health", 20'000'000, 20'000'000, 0, std::nullopt},
      {"synthetic-ai-adas", 33'000'000, 33'000'000, 0, std::nullopt},
      {"body", 50'000'000, 50'000'000, 0, std::nullopt},
      {"telemetry", 100'000'000, 100'000'000, 0, std::nullopt},
      {"logging", 500'000'000, 500'000'000, 0, std::nullopt},
  }};

  std::vector<JobRelease> releases;
  for (const auto& task : tasks) {
    const auto count = duration_ns <= task.task_phase_offset_ns
                           ? 0
                           : 1 + (duration_ns - task.task_phase_offset_ns - 1) /
                                     task.period_ns;
    if (count > maximum_jobs - releases.size()) {
      std::cerr << "duration would exceed the one-million-job limit\n";
      return 2;
    }
    if (count != 0 &&
        options.work_iterations >
            (maximum_total_work_iterations - total_work_iterations) / count) {
      std::cerr << "duration and work iterations exceed the one-hundred-million-operation limit\n";
      return 2;
    }
    total_work_iterations += count * options.work_iterations;
    const auto generated = generate_releases(task, options.run_id, 0, count);
    const auto* task_releases = std::get_if<std::vector<JobRelease>>(&generated);
    if (task_releases == nullptr) {
      std::cerr << "release generation rejected the selected configuration\n";
      return 2;
    }
    releases.insert(releases.end(), task_releases->begin(), task_releases->end());
  }
  std::stable_sort(releases.begin(), releases.end(), [](const JobRelease& left,
                                                        const JobRelease& right) {
    return left.release_ns < right.release_ns;
  });

  const auto origin_ns = monotonic_now();
  if (!origin_ns.has_value()) {
    std::cerr << "CLOCK_MONOTONIC read failed: " << std::strerror(errno) << '\n';
    return 1;
  }
  const auto maximum = std::numeric_limits<Nanoseconds>::max();
  if (duration_ns > maximum - *origin_ns) {
    std::cerr << "run end timestamp overflow\n";
    return 2;
  }
  const auto run_end_ns = *origin_ns + duration_ns;
  for (auto& release : releases) {
    if (release.release_ns > maximum - *origin_ns ||
        release.deadline_ns > maximum - *origin_ns ||
        (release.ttl_expiry_ns.has_value() &&
         *release.ttl_expiry_ns > maximum - *origin_ns)) {
      std::cerr << "absolute schedule timestamp overflow\n";
      return 2;
    }
    release.release_ns += *origin_ns;
    release.deadline_ns += *origin_ns;
    if (release.ttl_expiry_ns.has_value()) {
      *release.ttl_expiry_ns += *origin_ns;
    }
  }

  std::vector<Measurement> measurements;
  std::vector<TerminalOutcome> outcomes;
  measurements.reserve(releases.size());
  outcomes.reserve(releases.size());
  for (const auto& release : releases) {
    if (!wait_until(release.release_ns)) {
      std::cerr << "absolute CLOCK_MONOTONIC wait failed\n";
      return 1;
    }
    const auto actual_release_ns = monotonic_now();
    if (!actual_release_ns.has_value()) {
      std::cerr << "CLOCK_MONOTONIC read failed: " << std::strerror(errno) << '\n';
      return 1;
    }
    const auto checksum = execute_synthetic_cpu_work(
        options.work_iterations, options.seed, release.id.sequence);
    const auto work_completion_ns = monotonic_now();
    if (!work_completion_ns.has_value()) {
      std::cerr << "CLOCK_MONOTONIC read failed: " << std::strerror(errno) << '\n';
      return 1;
    }
    const auto status = classify_completion(release.deadline_ns, *work_completion_ns);
    measurements.push_back(
        {release, *actual_release_ns, *work_completion_ns, status, checksum});
    outcomes.push_back({release.id, status, std::nullopt, *work_completion_ns,
                        *work_completion_ns, *work_completion_ns});
  }
  if (!wait_until(run_end_ns)) {
    std::cerr << "absolute CLOCK_MONOTONIC run-end wait failed\n";
    return 1;
  }
  const auto observed_run_end_ns = monotonic_now();
  if (!observed_run_end_ns.has_value()) {
    std::cerr << "CLOCK_MONOTONIC read failed: " << std::strerror(errno) << '\n';
    return 1;
  }
  const auto accounting_result = account_terminal_outcomes(releases, outcomes);
  const auto* accounting = std::get_if<Accounting>(&accounting_result);
  if (accounting == nullptr) {
    std::cerr << "measured outcomes failed release accounting\n";
    return 1;
  }

  std::vector<Nanoseconds> response_times;
  std::vector<Nanoseconds> release_lateness;
  Nanoseconds finish_ns = *origin_ns;
  response_times.reserve(measurements.size());
  release_lateness.reserve(measurements.size());
  std::cout << "run_id,task_id,sequence,release_ns,actual_release_ns,release_lateness_ns,"
               "deadline_ns,work_completion_ns,result_delivery_ns,response_ns,terminal_status,checksum\n";
  for (const auto& measurement : measurements) {
    const auto lateness = measurement.actual_release_ns > measurement.release.release_ns
                              ? measurement.actual_release_ns - measurement.release.release_ns
                              : 0;
    const auto response = measurement.work_completion_ns - measurement.release.release_ns;
    release_lateness.push_back(lateness);
    response_times.push_back(response);
    finish_ns = std::max(finish_ns, measurement.work_completion_ns);
    std::cout << measurement.release.id.run_id << ',' << measurement.release.id.task_id << ','
              << measurement.release.id.sequence << ',' << measurement.release.release_ns << ','
              << measurement.actual_release_ns << ',' << lateness << ','
              << measurement.release.deadline_ns << ',' << measurement.work_completion_ns << ','
              << measurement.work_completion_ns << ',' << response << ','
              << status_name(measurement.status) << ',' << measurement.checksum << '\n';
  }
  std::sort(response_times.begin(), response_times.end());
  std::sort(release_lateness.begin(), release_lateness.end());
  finish_ns = std::max(finish_ns, *observed_run_end_ns);
  const auto measured_duration_ns = finish_ns - *origin_ns;
  const auto jobs_per_second = measured_duration_ns == 0
                                   ? 0.0
                                   : static_cast<double>(measurements.size()) * 1'000'000'000.0 /
                                         static_cast<double>(measured_duration_ns);
  std::cerr << "evidence_class=MEASURED_CPU_ONLY_SINGLE_THREAD\n"
            << "clock_source=CLOCK_MONOTONIC\nrun_id=" << options.run_id
            << "\nseed=" << options.seed << "\nduration_ms=" << options.duration_ms
            << "\nwork_iterations_per_job=" << options.work_iterations
            << "\nreleased_count=" << accounting->released
            << "\ncompleted_on_time_count=" << accounting->completed_on_time
            << "\nlate_count=" << accounting->late
            << "\ndropped_count=" << accounting->dropped
            << "\nexpired_count=" << accounting->expired
            << "\nunfinished_after_drain_count=" << accounting->unfinished_after_drain
            << "\ndeadline_miss_count=" << accounting->deadline_miss_count
            << "\ndeadline_miss_rate=" << *accounting->deadline_miss_rate
            << "\nresponse_sample_count=" << response_times.size()
            << "\nresponse_ns_p50=" << percentile(response_times, 50, 100)
            << "\nresponse_ns_p95=" << percentile(response_times, 95, 100)
            << "\nresponse_ns_p99=" << percentile(response_times, 99, 100)
            << "\nresponse_ns_max_observed=" << response_times.back()
            << "\nrelease_lateness_ns_p50=" << percentile(release_lateness, 50, 100)
            << "\nrelease_lateness_ns_p95=" << percentile(release_lateness, 95, 100)
            << "\nrelease_lateness_ns_p99=" << percentile(release_lateness, 99, 100)
            << "\nrelease_lateness_ns_max_observed=" << release_lateness.back()
            << "\nmeasured_duration_ns=" << measured_duration_ns
            << "\njobs_per_second=" << std::setprecision(12) << jobs_per_second
            << "\nlimitations=single-thread synthetic CPU loop; no queue, GPU, service transport, or calibrated task costs\n";
  return 0;
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage();
    return 0;
  }
  Options options;
  if (!parse_options(argc, argv, options)) {
    print_usage();
    return 2;
  }
  return run(options);
}
