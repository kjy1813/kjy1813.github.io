#include "runtime_baseline_internal.hpp"

#include "cp02/workload.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <optional>
#include <iostream>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

using zonalsdv::common::JobRelease;
using zonalsdv::common::Nanoseconds;
using zonalsdv::common::TaskSpec;
using zonalsdv::common::generate_releases;
using zonalsdv::sdv::DispatchResult;
using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::RuntimeRequest;
using zonalsdv::sdv::ServiceHandler;
using zonalsdv::sdv::VehicleServiceFramework;
using zonalsdv::sdv::deterministic_cpu_work;

constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;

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

std::string terminal_label(const zonalsdv::common::TerminalOutcome& outcome) {
  switch (outcome.status) {
    case zonalsdv::common::TerminalStatus::CompletedOnTime:
      return "COMPLETED_ON_TIME";
    case zonalsdv::common::TerminalStatus::Late:
      return "LATE";
    case zonalsdv::common::TerminalStatus::Dropped:
      if (outcome.reason == zonalsdv::common::TerminalReason::QueueFull) {
        return "DROPPED_QUEUE_FULL";
      }
      if (outcome.reason == zonalsdv::common::TerminalReason::HandlerFailed) {
        return "DROPPED_HANDLER_FAILED";
      }
      return "DROPPED";
    case zonalsdv::common::TerminalStatus::Expired:
      if (outcome.reason == zonalsdv::common::TerminalReason::TtlExpiredBeforeWork) {
        return "EXPIRED_BEFORE_WORK";
      }
      return "EXPIRED_AFTER_WORK";
    case zonalsdv::common::TerminalStatus::UnfinishedAfterDrain:
      return "UNFINISHED_AFTER_DRAIN";
  }
  return "INVALID_TERMINAL_STATUS";
}

std::optional<RunSummary> run_repetition(const Options& options,
                                         const std::uint64_t repetition) {
  auto run_id = options.run_id + "-r" + std::to_string(repetition + 1);
  if (!zonalsdv::common::is_valid_run_id(run_id)) return std::nullopt;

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
    const auto index = static_cast<std::size_t>(request.release.id.sequence);
    std::lock_guard lock(records_mutex);
    if (records[index].has_value()) {
      records[index]->work_start_ns = work_start_ns;
      records[index]->checksum = checksum;
    }
  };
  if (!runtime.register_service("cpu", handler) || !runtime.start()) {
    return std::nullopt;
  }

  for (const auto& release : *releases) {
    std::this_thread::sleep_until(to_time_point(release.release_ns));
    const auto actual_release_ns = monotonic_now_ns();
    const auto index = static_cast<std::size_t>(release.id.sequence);
    {
      std::lock_guard lock(records_mutex);
      records[index] = CompletionRecord{release, actual_release_ns, std::nullopt,
                                        std::nullopt, std::nullopt, std::nullopt,
                                        {}, 0};
    }
    const auto dispatch_result = runtime.dispatch(
        "cpu", RuntimeRequest{release, actual_release_ns,
                              static_cast<std::int32_t>(release.id.sequence % 3)});
    if (dispatch_result == DispatchResult::Accepted) continue;
    if (dispatch_result != DispatchResult::QueueFull) {
      runtime.stop();
      return std::nullopt;
    }
  }

  if (!runtime.wait_idle(std::chrono::seconds{60})) {
    runtime.stop();
    return std::nullopt;
  }
  runtime.stop();
  const auto outcomes = runtime.terminal_outcomes();
  if (outcomes.size() != records.size()) return std::nullopt;
  for (const auto& outcome : outcomes) {
    const auto index = static_cast<std::size_t>(outcome.id.sequence);
    if (index >= records.size() || !records[index].has_value() ||
        records[index]->release.id.run_id != outcome.id.run_id ||
        records[index]->release.id.task_id != outcome.id.task_id ||
        records[index]->release.id.sequence != outcome.id.sequence) {
      return std::nullopt;
    }
    auto& record = *records[index];
    record.completion_ns = outcome.work_completion_ns;
    record.terminal_status = terminal_label(outcome);
    if (outcome.result_delivery_ns.has_value()) {
      record.response_ns = *outcome.result_delivery_ns - record.release.release_ns;
      record.actual_response_ns =
          *outcome.result_delivery_ns - record.actual_release_ns;
    }
  }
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

}

int run(const Options& options, std::ostream& csv_output) {
  csv_output << "run_id,task_id,sequence,release_ns,actual_release_ns,release_lateness_ns,work_start_ns,deadline_ns,completion_ns,response_ns,actual_response_ns,cpu_work_ns,terminal_status,checksum\n";
  for (std::uint64_t repetition = 0; repetition < options.repetitions; ++repetition) {
    const auto summary = run_repetition(options, repetition);
    if (!summary.has_value()) {
      std::cerr << "runtime baseline failed to configure, dispatch or drain a run\n";
      return 2;
    }
    if (!write_csv_records(*summary, csv_output)) {
      std::cerr << "CSV output write failed\n";
      return 2;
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
