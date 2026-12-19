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
#include <utility>
#include <vector>

namespace {

using zonalsdv::common::is_valid_run_id;
using zonalsdv::sdv::SchedulingPolicy;
using zonalsdv::sdv::baseline::AdmissionMode;
using zonalsdv::sdv::baseline::Options;
using zonalsdv::sdv::baseline::TaskConfig;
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

bool parse_admission_mode(const std::string_view text,
                          AdmissionMode& admission_mode) {
  if (text == "per-job") {
    admission_mode = AdmissionMode::PerJob;
    return true;
  }
  if (text == "same-release-batch") {
    admission_mode = AdmissionMode::SameReleaseBatch;
    return true;
  }
  return false;
}

bool valid_task_id(const std::string_view value) {
  if (value.empty()) return false;
  for (const unsigned char byte : value) {
    if (!((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
          (byte >= '0' && byte <= '9') || byte == '-' || byte == '_')) {
      return false;
    }
  }
  return true;
}

bool parse_task(const std::string_view text, TaskConfig& task) {
  std::vector<std::string_view> fields;
  std::size_t start = 0;
  while (start <= text.size()) {
    const auto comma = text.find(',', start);
    fields.push_back(text.substr(start, comma == std::string_view::npos
                                           ? text.size() - start
                                           : comma - start));
    if (comma == std::string_view::npos) break;
    start = comma + 1;
  }
  std::uint64_t priority = 0;
  if (fields.size() != 8 || !valid_task_id(fields[0]) ||
      !parse_unsigned(fields[1], task.jobs) ||
      !parse_unsigned(fields[2], task.period_ns) ||
      !parse_unsigned(fields[3], task.relative_deadline_ns) ||
      !parse_unsigned(fields[4], task.phase_ns) ||
      !parse_unsigned(fields[5], priority) ||
      !parse_unsigned(fields[6], task.burst_size) ||
      !parse_unsigned(fields[7], task.work_iterations) ||
      priority > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
    return false;
  }
  task.task_id = fields[0];
  task.priority = static_cast<std::int32_t>(priority);
  return task.jobs > 0 && task.period_ns > 0 && task.relative_deadline_ns > 0 &&
         task.relative_deadline_ns <= task.period_ns && task.burst_size > 0 &&
         task.burst_size <= task.jobs && task.work_iterations > 0 &&
         task.work_iterations <= 10'000'000 &&
         task.phase_ns <= maximum_run_duration_ns;
}

void print_usage() {
  std::cerr << "Usage: runtime_baseline RUN_ID REPEATS JOBS WORK_ITERATIONS WORKERS "
               "QUEUE_CAPACITY fifo|static-priority|edf on|off PERIOD_NS "
               "RELATIVE_DEADLINE_NS [--csv-output PATH] [--bundle-output PATH] "
                 "[--seed N] [--trace-capacity N] "
                 "[--admission-mode per-job|same-release-batch] "
                 "[--task ID,JOBS,PERIOD_NS,DEADLINE_NS,PHASE_NS,PRIORITY,"
                "BURST_SIZE,WORK_ITERATIONS]...\n";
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
  if (!parse_unsigned(argv[9], options.period_ns) || options.period_ns == 0 ||
      !parse_unsigned(argv[10], options.relative_deadline_ns) ||
      options.relative_deadline_ns == 0 ||
      options.relative_deadline_ns > options.period_ns) {
    return false;
  }
  bool csv_seen = false;
  bool bundle_seen = false;
  bool seed_seen = false;
  bool trace_capacity_seen = false;
  bool admission_mode_seen = false;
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
    } else if (flag == "--trace-capacity" && !trace_capacity_seen) {
      if (!parse_unsigned(value, options.trace_capacity)) return false;
      trace_capacity_seen = true;
    } else if (flag == "--admission-mode" && !admission_mode_seen) {
      if (!parse_admission_mode(value, options.admission_mode)) return false;
      admission_mode_seen = true;
    } else if (flag == "--task") {
      TaskConfig task;
      if (!parse_task(value, task)) return false;
      options.tasks.push_back(std::move(task));
      options.explicit_task_graph = true;
    } else {
      return false;
    }
  }
  if (options.tasks.empty()) {
    options.tasks.push_back(TaskConfig{"synthetic-cpu", options.jobs,
                                       options.period_ns,
                                       options.relative_deadline_ns, 0, 0, 1,
                                       options.work_iterations});
  }
  std::uint64_t task_jobs = 0;
  std::uint64_t total_work = 0;
  for (std::size_t task_index = 0; task_index < options.tasks.size(); ++task_index) {
    const auto& task = options.tasks[task_index];
    for (std::size_t other = 0; other < task_index; ++other) {
      if (options.tasks[other].task_id == task.task_id) return false;
    }
    if (task_jobs > maximum_jobs - task.jobs ||
        task.work_iterations > maximum_total_work / task.jobs ||
        total_work > maximum_total_work - task.work_iterations * task.jobs) {
      return false;
    }
    task_jobs += task.jobs;
    total_work += task.work_iterations * task.jobs;
  }
  if (!trace_capacity_seen) {
    options.trace_capacity = std::min<std::uint64_t>(task_jobs * 4, 100'000);
  }
  return is_valid_run_id(options.run_id) && options.run_id.size() <= 120 &&
         options.repetitions > 0 && options.repetitions <= maximum_repetitions &&
          options.jobs > 0 && options.jobs <= maximum_jobs && task_jobs == options.jobs &&
         options.work_iterations > 0 && options.work_iterations <= 10'000'000 &&
         options.jobs <= maximum_total_work / options.work_iterations &&
         options.workers > 0 && options.workers <= zonalsdv::sdv::max_worker_count &&
         options.queue_capacity > 0 &&
          options.queue_capacity <= zonalsdv::sdv::max_queue_capacity &&
          options.trace_capacity <= zonalsdv::sdv::max_trace_capacity &&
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
    ExecutionResult execution;
    execution.exit_code = 2;
    execution.failure = failure;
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
      ExecutionResult execution;
      execution.exit_code = 2;
      execution.failure = failure;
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
