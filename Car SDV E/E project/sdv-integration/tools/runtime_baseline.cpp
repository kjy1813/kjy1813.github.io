#include "runtime_baseline_internal.hpp"

#include "cp02/workload.hpp"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string_view>

namespace {

using zonalsdv::common::is_valid_run_id;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::baseline::Options;
using zonalsdv::sdv::baseline::run;

constexpr std::uint64_t maximum_jobs = 100'000;
constexpr std::uint64_t maximum_repetitions = 20;
constexpr std::uint64_t maximum_total_work = 100'000'000;
constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;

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
