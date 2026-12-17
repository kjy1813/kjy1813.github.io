#include "runtime_baseline_internal.hpp"
#include "runtime_baseline_file.hpp"
#include "runtime_baseline_provenance.hpp"

#include "cp02/workload.hpp"

#include <charconv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <streambuf>
#include <string>
#include <string_view>
#include <vector>

namespace {

using zonalsdv::common::is_valid_run_id;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::baseline::Options;
using zonalsdv::sdv::baseline::ExecutionResult;
using zonalsdv::sdv::baseline::DurableOutputFile;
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
               "RELATIVE_DEADLINE_NS [--csv-output PATH] [--bundle-output PATH] "
               "[--seed N]\n";
}

bool parse_options(const int argc, char** argv, Options& options) {
  std::uint64_t tracing_value = 0;
  if (argc < 11 || (argc - 11) % 2 != 0) return false;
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
  bool csv_seen = false;
  bool bundle_seen = false;
  bool seed_seen = false;
  for (int index = 11; index < argc; index += 2) {
    const std::string_view flag{argv[index]};
    const std::string_view value{argv[index + 1]};
    if (value.empty()) return false;
    if (flag == "--csv-output" && !csv_seen) {
      options.csv_output_path = value;
      csv_seen = true;
    } else if (flag == "--bundle-output" && !bundle_seen) {
      options.bundle_output_path = value;
      bundle_seen = true;
    } else if (flag == "--seed" && !seed_seen) {
      if (!parse_unsigned(value, options.seed)) return false;
      seed_seen = true;
    } else {
      return false;
    }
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
          options.seed <= std::numeric_limits<std::uint64_t>::max() -
                              options.jobs - options.repetitions + 1 &&
          options.period_ns <= maximum_run_duration_ns &&
          (options.jobs - 1) <= maximum_run_duration_ns / options.period_ns;
}

class TeeBuffer final : public std::streambuf {
 public:
  TeeBuffer(std::streambuf* first, std::streambuf* second)
      : first_{first}, second_{second} {}

 protected:
  int overflow(const int character) override {
    if (character == traits_type::eof()) return traits_type::not_eof(character);
    const auto value = static_cast<char>(character);
    const bool first_ok = first_->sputc(value) != traits_type::eof();
    const bool second_ok = second_->sputc(value) != traits_type::eof();
    return first_ok && second_ok ? character : traits_type::eof();
  }

  int sync() override {
    return first_->pubsync() == 0 && second_->pubsync() == 0 ? 0 : -1;
  }

 private:
  std::streambuf* first_;
  std::streambuf* second_;
};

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
  std::vector<std::string> invocation;
  invocation.reserve(static_cast<std::size_t>(argc));
  for (int index = 0; index < argc; ++index) invocation.emplace_back(argv[index]);
  std::string bundle_error;
  const auto bundle = zonalsdv::sdv::baseline::initialize_run_bundle(
      options, invocation, bundle_error);
  if (!bundle.has_value()) {
    std::cerr << bundle_error << '\n';
    return 2;
  }
  std::string output_error;
  auto bundle_csv = DurableOutputFile::open(bundle->result_path, false,
                                            output_error);
  if (!bundle_csv) {
    const std::string failure{"unable to open run bundle result path"};
    const ExecutionResult execution{2, failure};
    zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                  bundle_error);
    std::cerr << failure << '\n';
    return 2;
  }
  std::unique_ptr<DurableOutputFile> requested_csv;
  std::ostream* mirror_output = &std::cout;
  if (!options.csv_output_path.empty()) {
    requested_csv = DurableOutputFile::open(options.csv_output_path, true,
                                            output_error);
    if (!requested_csv) {
      bundle_csv->finish(output_error);
      const std::string failure{"unable to open CSV output path"};
      const ExecutionResult execution{2, failure};
      zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                    bundle_error);
      std::cerr << failure << '\n';
      return 2;
    }
    mirror_output = &requested_csv->stream();
  }
  TeeBuffer tee_buffer{bundle_csv->stream().rdbuf(), mirror_output->rdbuf()};
  std::ostream csv_output{&tee_buffer};
  auto execution = run(options, csv_output);
  csv_output.flush();
  const bool bundle_finished = bundle_csv->finish(output_error);
  const bool requested_finished = !requested_csv ||
                                  requested_csv->finish(output_error);
  if (!csv_output || !bundle_finished || !requested_finished) {
    execution.exit_code = 2;
    execution.failure = "CSV output write, flush or sync failed";
  }
  if (!zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                     bundle_error)) {
    std::cerr << bundle_error << '\n';
    return 2;
  }
  std::cerr << "run_bundle_path=" << bundle->directory_path << '\n';
  return execution.exit_code;
}
