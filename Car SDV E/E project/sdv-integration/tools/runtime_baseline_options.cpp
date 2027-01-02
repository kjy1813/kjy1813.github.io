#include "runtime_baseline_options.hpp"

#include "cp02/workload.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace zonalsdv::sdv::baseline {
namespace {

constexpr std::uint64_t maximum_jobs = 100'000;
constexpr std::uint64_t maximum_repetitions = 20;
constexpr std::uint64_t maximum_total_work = 100'000'000;
constexpr std::uint64_t maximum_run_duration_ns = 3'600'000'000'000ULL;

bool parse_unsigned(const std::string_view text, std::uint64_t& value) {
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parse_policy(const std::string_view text, SchedulingPolicy& policy,
                  zonalsdv::sdv::PolicyIntervention& intervention) {
  intervention = zonalsdv::sdv::PolicyIntervention::None;
  if (text == "fifo") policy = SchedulingPolicy::Fifo;
  else if (text == "static-priority") policy = SchedulingPolicy::StaticPriority;
  else if (text == "edf") policy = SchedulingPolicy::EarliestDeadlineFirst;
  else if (text == "fixed-guard") policy = SchedulingPolicy::FixedLookaheadGuard;
  else if (text == "release-edf") policy = SchedulingPolicy::ReleaseAwareEdf;
  else if (text == "cost-slack") policy = SchedulingPolicy::ReleaseAwareCostSlack;
  else if (text == "pcas") policy = SchedulingPolicy::Pcas;
  else if (text == "pcas-no-counterfactual") {
    policy = SchedulingPolicy::Pcas;
    intervention = zonalsdv::sdv::PolicyIntervention::PcasNoCounterfactual;
  } else if (text == "pcas-no-risk-gate") {
    policy = SchedulingPolicy::Pcas;
    intervention = zonalsdv::sdv::PolicyIntervention::PcasNoRiskGate;
  } else if (text == "pcas-no-alternative") {
    policy = SchedulingPolicy::Pcas;
    intervention = zonalsdv::sdv::PolicyIntervention::PcasNoAlternative;
  } else if (text == "pcas-no-wait") {
    policy = SchedulingPolicy::Pcas;
    intervention = zonalsdv::sdv::PolicyIntervention::PcasNoWait;
  } else if (text == "fixed-guard-no-wait") {
    policy = SchedulingPolicy::FixedLookaheadGuard;
    intervention = zonalsdv::sdv::PolicyIntervention::FixedGuardSuppressWait;
  }
  else return false;
  return true;
}

bool parse_admission_mode(const std::string_view text,
                          AdmissionMode& admission_mode) {
  if (text == "per-job") admission_mode = AdmissionMode::PerJob;
  else if (text == "same-release-batch") {
    admission_mode = AdmissionMode::SameReleaseBatch;
  } else return false;
  return true;
}

bool valid_task_id(const std::string_view value) {
  if (value.empty()) return false;
  return std::all_of(value.begin(), value.end(), [](const unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
           (byte >= '0' && byte <= '9') || byte == '-' || byte == '_';
  });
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
  if ((fields.size() != 8 && fields.size() != 9) ||
      !valid_task_id(fields[0]) || !parse_unsigned(fields[1], task.jobs) ||
      !parse_unsigned(fields[2], task.period_ns) ||
      !parse_unsigned(fields[3], task.relative_deadline_ns) ||
      !parse_unsigned(fields[4], task.phase_ns) ||
      !parse_unsigned(fields[5], priority) ||
      !parse_unsigned(fields[6], task.burst_size) ||
      !parse_unsigned(fields[7], task.work_iterations) ||
      (fields.size() == 9 &&
       !parse_unsigned(fields[8], task.estimated_cost_ns)) ||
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

bool parse_optional_flags(const int argc, char** argv, Options& options,
                          bool& release_parameters_complete) {
  bool csv_seen = false;
  bool bundle_seen = false;
  bool seed_seen = false;
  bool trace_capacity_seen = false;
  bool admission_mode_seen = false;
  bool lookahead_seen = false;
  bool release_jitter_seen = false;
  bool guard_seen = false;
  bool max_defer_seen = false;
  bool result_freshness_seen = false;
  bool source_sample_period_seen = false;
  bool clock_uncertainty_seen = false;
  bool freshness_uncertainty_seen = false;
  bool pcas_budget_seen = false;
  bool pcas_prediction_step_budget_seen = false;
  bool pcas_stale_seen = false;
  bool pcas_confidence_seen = false;
  bool pcas_cache_seen = false;
  bool pcas_work_seen = false;
  bool pcas_static_seen = false;
  bool pcas_incremental_seen = false;
  bool mts_level_seen = false;
  bool mts_recovery_seen = false;
  bool mts_observation_seen = false;
  for (int index = 11; index < argc; index += 2) {
    const std::string_view flag{argv[index]};
    const std::string_view value{argv[index + 1]};
    if (value.empty()) return false;
    if (flag == "--csv-output" && !csv_seen) {
      options.csv_output_path = value; csv_seen = true;
    } else if (flag == "--bundle-output" && !bundle_seen) {
      options.bundle_output_path = value; bundle_seen = true;
    } else if (flag == "--seed" && !seed_seen) {
      if (!parse_unsigned(value, options.seed)) return false;
      seed_seen = true;
    } else if (flag == "--trace-capacity" && !trace_capacity_seen) {
      if (!parse_unsigned(value, options.trace_capacity)) return false;
      trace_capacity_seen = true;
    } else if (flag == "--admission-mode" && !admission_mode_seen) {
      if (!parse_admission_mode(value, options.admission_mode)) return false;
      admission_mode_seen = true;
    } else if (flag == "--lookahead-ns" && !lookahead_seen) {
      if (!parse_unsigned(value, options.lookahead_ns)) return false;
      lookahead_seen = true;
    } else if (flag == "--release-jitter-ns" && !release_jitter_seen) {
      if (!parse_unsigned(value, options.release_jitter_ns)) return false;
      release_jitter_seen = true;
    } else if (flag == "--guard-ns" && !guard_seen) {
      if (!parse_unsigned(value, options.guard_ns)) return false;
      guard_seen = true;
    } else if (flag == "--max-defer-ns" && !max_defer_seen) {
      if (!parse_unsigned(value, options.max_defer_ns)) return false;
      max_defer_seen = true;
    } else if (flag == "--result-freshness-limit-ns" &&
               !result_freshness_seen) {
      std::uint64_t parsed = 0;
      if (!parse_unsigned(value, parsed) || parsed == 0) return false;
      options.result_freshness_limit_ns = parsed;
      result_freshness_seen = true;
    } else if (flag == "--source-sample-period-ns" &&
               !source_sample_period_seen) {
      std::uint64_t parsed = 0;
      if (!parse_unsigned(value, parsed) || parsed == 0) return false;
      options.source_sample_period_ns = parsed;
      source_sample_period_seen = true;
    } else if (flag == "--configured-clock-offset-uncertainty-ns" &&
               !clock_uncertainty_seen) {
      std::uint64_t parsed = 0;
      if (!parse_unsigned(value, parsed)) return false;
      options.configured_clock_offset_uncertainty_ns = parsed;
      clock_uncertainty_seen = true;
    } else if (flag == "--freshness-uncertainty-limit-ns" &&
               !freshness_uncertainty_seen) {
      std::uint64_t parsed = 0;
      if (!parse_unsigned(value, parsed)) return false;
      options.freshness_uncertainty_limit_ns = parsed;
      freshness_uncertainty_seen = true;
    } else if (flag == "--pcas-budget" && !pcas_budget_seen) {
      if (!parse_unsigned(value, options.pcas_budget) || options.pcas_budget == 0) {
        return false;
      }
      pcas_budget_seen = true;
    } else if (flag == "--pcas-prediction-step-budget" &&
               !pcas_prediction_step_budget_seen) {
      if (!parse_unsigned(value, options.pcas_prediction_step_budget) ||
          options.pcas_prediction_step_budget == 0) return false;
      pcas_prediction_step_budget_seen = true;
    } else if (flag == "--pcas-stale-after-ns" && !pcas_stale_seen) {
      if (!parse_unsigned(value, options.pcas_stale_after_ns) ||
          options.pcas_stale_after_ns == 0) return false;
      pcas_stale_seen = true;
    } else if (flag == "--pcas-confidence-milli" && !pcas_confidence_seen) {
      std::uint64_t parsed = 0;
      if (!parse_unsigned(value, parsed) || parsed > 1000) return false;
      options.pcas_confidence_milli = static_cast<std::uint16_t>(parsed);
      pcas_confidence_seen = true;
    } else if (flag == "--pcas-forecast-cache" && !pcas_cache_seen) {
      if (value != "on" && value != "off") return false;
      options.pcas_forecast_query_cache = value == "on";
      pcas_cache_seen = true;
    } else if (flag == "--pcas-static-periodic" && !pcas_static_seen) {
      if (value != "on" && value != "off") return false;
      options.pcas_static_periodic_metadata = value == "on";
      pcas_static_seen = true;
    } else if (flag == "--pcas-incremental-periodic" && !pcas_incremental_seen) {
      if (value != "on" && value != "off") return false;
      options.pcas_incremental_periodic_index = value == "on";
      pcas_incremental_seen = true;
    } else if (flag == "--mts-eq-level" && !mts_level_seen) {
      if (value == "l0") options.mts_eq_level = MtsEqLevel::Reference;
      else if (value == "l1") options.mts_eq_level = MtsEqLevel::Static;
      else if (value == "l2") options.mts_eq_level = MtsEqLevel::Incremental;
      else if (value == "l3") options.mts_eq_level = MtsEqLevel::CertifiedBoundary;
      else return false;
      mts_level_seen = true;
    } else if (flag == "--mts-eq-recovery" && !mts_recovery_seen) {
      if (value != "on" && value != "off") return false;
      options.mts_eq_auto_recovery = value == "on";
      mts_recovery_seen = true;
    } else if (flag == "--mts-eq-observe" && !mts_observation_seen) {
      if (value != "on" && value != "off") return false;
      options.mts_eq_dual_observation = value == "on";
      mts_observation_seen = true;
    } else if (flag == "--pcas-work-diagnostics" && !pcas_work_seen) {
      if (value != "on" && value != "off") return false;
      options.pcas_work_diagnostics = value == "on";
      pcas_work_seen = true;
    } else if (flag == "--task") {
      TaskConfig task;
      if (!parse_task(value, task)) return false;
      options.tasks.push_back(std::move(task));
      options.explicit_task_graph = true;
    } else return false;
  }
  if ((mts_level_seen && (pcas_cache_seen || pcas_static_seen || pcas_incremental_seen)) ||
      (mts_recovery_seen && !mts_level_seen)) return false;
  if (!trace_capacity_seen) {
    options.trace_capacity = std::min<std::uint64_t>(options.jobs * 4, 100'000);
  }
  release_parameters_complete = lookahead_seen && release_jitter_seen &&
                                guard_seen && max_defer_seen;
  return true;
}

}

void print_usage() {
  std::cerr << "Usage: runtime_baseline RUN_ID REPEATS JOBS WORK_ITERATIONS WORKERS "
               "QUEUE_CAPACITY fifo|static-priority|edf|fixed-guard|fixed-guard-no-wait|release-edf|cost-slack|pcas|pcas-no-counterfactual|pcas-no-risk-gate|pcas-no-alternative|pcas-no-wait "
               "on|off PERIOD_NS RELATIVE_DEADLINE_NS [--csv-output PATH] "
               "[--bundle-output PATH] [--seed N] [--trace-capacity N] "
               "[--admission-mode per-job|same-release-batch] [--lookahead-ns N] "
                "[--release-jitter-ns N] [--guard-ns N] [--max-defer-ns N] "
                 "[--result-freshness-limit-ns N] "
                 "[--source-sample-period-ns N] "
                 "[--configured-clock-offset-uncertainty-ns N] "
                  "[--freshness-uncertainty-limit-ns N] [--pcas-budget N] "
                  "[--pcas-prediction-step-budget N] "
                   "[--pcas-stale-after-ns N] "
                   "[--pcas-forecast-cache on|off] "
                   "[--pcas-work-diagnostics on|off] "
                   "[--pcas-static-periodic on|off] "
                    "[--pcas-incremental-periodic on|off] "
                    "[--mts-eq-level l0|l1|l2|l3] [--mts-eq-recovery on|off] "
                    "[--mts-eq-observe on|off] "
                  "[--pcas-confidence-milli 0..1000] "
               "[--task ID,JOBS,PERIOD_NS,DEADLINE_NS,PHASE_NS,PRIORITY,"
               "BURST_SIZE,WORK_ITERATIONS[,ESTIMATED_COST_NS]]...\n"
                 "fixed-guard, release-edf, cost-slack, and pcas require one worker, "
                "same-release-batch, and all four bounded-policy options; "
                "fixed-guard requires lookahead-ns greater than or equal to guard-ns; "
               "release-edf and cost-slack also require per-task cost estimates; "
               "estimates plus guard are heuristic and provide no individual "
               "feasibility or hard-real-time guarantee.\n";
}

bool parse_options(const int argc, char** argv, Options& options) {
  if (argc < 11 || (argc - 11) % 2 != 0) return false;
  options.run_id = argv[1];
  if (!parse_unsigned(argv[2], options.repetitions) ||
      !parse_unsigned(argv[3], options.jobs) ||
      !parse_unsigned(argv[4], options.work_iterations) ||
      !parse_unsigned(argv[5], options.workers) ||
      !parse_unsigned(argv[6], options.queue_capacity) ||
       !parse_policy(argv[7], options.policy, options.intervention)) return false;
  options.policy_name = argv[7];
  const std::string_view trace{argv[8]};
  if (trace != "on" && trace != "off") return false;
  options.tracing_enabled = trace == "on";
  if (!parse_unsigned(argv[9], options.period_ns) || options.period_ns == 0 ||
      !parse_unsigned(argv[10], options.relative_deadline_ns) ||
      options.relative_deadline_ns == 0 ||
      options.relative_deadline_ns > options.period_ns) return false;
  bool release_parameters_complete = false;
  if (!parse_optional_flags(argc, argv, options, release_parameters_complete)) {
    return false;
  }
  if (options.tasks.empty()) {
    options.tasks.push_back(TaskConfig{"synthetic-cpu", options.jobs,
        options.period_ns, options.relative_deadline_ns, 0, 0, 1,
        options.work_iterations, 0});
  }
  std::uint64_t task_jobs = 0;
  std::uint64_t total_work = 0;
  for (std::size_t index = 0; index < options.tasks.size(); ++index) {
    const auto& task = options.tasks[index];
    for (std::size_t other = 0; other < index; ++other) {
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
  const bool release_aware = options.policy == SchedulingPolicy::FixedLookaheadGuard ||
       options.policy == SchedulingPolicy::ReleaseAwareEdf ||
       options.policy == SchedulingPolicy::ReleaseAwareCostSlack ||
       options.policy == SchedulingPolicy::Pcas;
  const bool estimates_required =
       options.policy == SchedulingPolicy::ReleaseAwareEdf ||
       options.policy == SchedulingPolicy::ReleaseAwareCostSlack ||
       options.policy == SchedulingPolicy::Pcas;
  const bool estimates_present = std::all_of(
      options.tasks.begin(), options.tasks.end(),
      [](const auto& task) { return task.estimated_cost_ns > 0; });
  const bool release_options_valid = !release_aware ||
      (release_parameters_complete && options.lookahead_ns > 0 &&
       options.max_defer_ns > 0 && options.workers == 1 &&
       (options.policy != SchedulingPolicy::FixedLookaheadGuard ||
        options.lookahead_ns >= options.guard_ns) &&
       options.lookahead_ns <= max_release_aware_interval_ns &&
       options.release_jitter_ns <= max_release_aware_interval_ns &&
       options.guard_ns <= max_release_aware_interval_ns &&
       options.max_defer_ns <= max_release_aware_interval_ns &&
         options.admission_mode == AdmissionMode::SameReleaseBatch &&
          (!estimates_required || estimates_present));
  const bool pcas_options_valid = options.policy != SchedulingPolicy::Pcas ||
       (options.pcas_budget > 0 && options.pcas_budget <= 100'000 &&
        options.pcas_prediction_step_budget > 0 &&
        options.pcas_prediction_step_budget <= 10'000'000 &&
       options.pcas_stale_after_ns > 0 &&
       options.pcas_stale_after_ns <= max_release_aware_interval_ns);
  const bool freshness_options_valid =
      (options.result_freshness_limit_ns.has_value() &&
       options.source_sample_period_ns.has_value() &&
       *options.source_sample_period_ns <= maximum_run_duration_ns) ||
      (!options.result_freshness_limit_ns.has_value() &&
       !options.source_sample_period_ns.has_value() &&
       !options.configured_clock_offset_uncertainty_ns.has_value() &&
       !options.freshness_uncertainty_limit_ns.has_value());
  return zonalsdv::common::is_valid_run_id(options.run_id) &&
      options.run_id.size() <= 120 && options.repetitions > 0 &&
      options.repetitions <= maximum_repetitions && options.jobs > 0 &&
      options.jobs <= maximum_jobs && task_jobs == options.jobs &&
      options.work_iterations > 0 && options.work_iterations <= 10'000'000 &&
      options.jobs <= maximum_total_work / options.work_iterations &&
      options.workers > 0 && options.workers <= max_worker_count &&
      options.queue_capacity > 0 && options.queue_capacity <= max_queue_capacity &&
      options.trace_capacity <= max_trace_capacity &&
      options.seed <= std::numeric_limits<std::uint64_t>::max() -
                          options.jobs - options.repetitions + 1 &&
      options.period_ns <= maximum_run_duration_ns &&
      (options.jobs - 1) <= maximum_run_duration_ns / options.period_ns &&
        release_options_valid && pcas_options_valid && freshness_options_valid &&
        (!options.pcas_forecast_query_cache || options.policy == SchedulingPolicy::Pcas) &&
        (!options.pcas_static_periodic_metadata || options.policy == SchedulingPolicy::Pcas) &&
         (!options.pcas_incremental_periodic_index || options.policy == SchedulingPolicy::Pcas) &&
         (!options.mts_eq_level || options.policy == SchedulingPolicy::Pcas) &&
         (!options.mts_eq_dual_observation.value_or(false) || options.tracing_enabled) &&
        (!options.pcas_work_diagnostics ||
         (options.policy == SchedulingPolicy::Pcas && options.tracing_enabled));
}

}
