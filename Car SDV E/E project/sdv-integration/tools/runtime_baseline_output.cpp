#include "runtime_baseline_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <ostream>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

std::uint64_t percentile(const std::vector<std::uint64_t>& sorted_values,
                         const std::size_t percentage) {
  const auto index = (sorted_values.size() - 1) * percentage / 100;
  return sorted_values[index];
}

}

bool write_csv_records(const RunSummary& summary, std::ostream& csv_output) {
  for (const auto& record : summary.records) {
    csv_output << summary.run_id << ',' << record.release.id.task_id << ','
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
    if (!csv_output) return false;
  }
  return true;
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
  std::cerr << "evidence_class=MEASURED_SYNTHETIC_CPU_WORKLOAD\n"
            << "run_id=" << summary.run_id << "\noffered_count=" << summary.offered
            << "\nreleased_count=" << counts.released
            << "\ncompleted_on_time_count=" << counts.completed_on_time
            << "\nlate_count=" << counts.late
            << "\ndropped_count=" << counts.dropped
            << "\ndropped_queue_full_count=" << counts.queue_full
            << "\nexpired_before_work_count=" << counts.expired_before_work
            << "\nexpired_after_work_count=" << counts.expired_after_work
            << "\nunfinished_after_drain_count=" << counts.unfinished_after_drain
            << "\ncapacity_reached_count=" << counts.capacity_reached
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

}
