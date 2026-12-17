#include "cp02/workload.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::Nanoseconds;
using zonalsdv::common::TaskSpec;
using zonalsdv::common::TerminalStatus;
using zonalsdv::common::classify_completion;
using zonalsdv::common::generate_releases;
using zonalsdv::common::is_valid_run_id;

constexpr Nanoseconds nanoseconds_per_millisecond = 1'000'000;
constexpr std::uint64_t maximum_jobs = 1'000'000;

enum class Scenario { Steady, PerceptionBurst, LoggingBurst };

struct Options {
  std::string run_id;
  Scenario scenario{Scenario::Steady};
  std::uint64_t duration_ms{1'000};
  std::uint64_t seed{1};
  std::uint64_t burst_start_ms{250};
  std::uint64_t burst_duration_ms{250};
  std::uint64_t burst_period_ms{5};
  Nanoseconds modeled_work_cost_ns{1'000};
};

struct ScheduledJob {
  std::string task_id;
  Nanoseconds period_ns;
  Nanoseconds relative_deadline_ns;
  Nanoseconds release_ns;
};

struct BurstPlan {
  std::string_view task_id;
  Nanoseconds start_ns;
  Nanoseconds end_ns;
  Nanoseconds period_ns;
};

struct ReleasePlan {
  const Options& options;
  Nanoseconds duration_ns;
  std::optional<BurstPlan> burst;
  std::vector<ScheduledJob> jobs;
};

struct VirtualPlant {
  double speed_mps{0.0};
  double position_m{0.0};

  void step(const double normalized_request, const double timestep_s) {
    const auto acceleration_mps2 = normalized_request * 2.0;
    speed_mps = std::clamp(speed_mps + acceleration_mps2 * timestep_s, 0.0, 70.0);
    position_m += speed_mps * timestep_s;
  }
};

void print_usage() {
  std::cerr << "Usage: workload_runner --run-id ID [--scenario steady|perception-burst|logging-burst] "
               "[--duration-ms N] [--seed N] [--burst-start-ms N] "
               "[--burst-duration-ms N] [--burst-period-ms N] [--modeled-work-cost-ns N]\n";
}

bool parse_unsigned(const std::string_view value, std::uint64_t& parsed) {
  const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
  return result.ec == std::errc{} && result.ptr == value.data() + value.size();
}

bool parse_options(const int argc, char** argv, Options& options) {
  for (int index = 1; index < argc; ++index) {
    const std::string_view key{argv[index]};
    if (key == "--help") {
      return false;
    }
    if (index + 1 >= argc) {
      return false;
    }
    const std::string_view value{argv[++index]};
    if (key == "--run-id") {
      options.run_id = value;
    } else if (key == "--scenario") {
      if (value == "steady") {
        options.scenario = Scenario::Steady;
      } else if (value == "perception-burst") {
        options.scenario = Scenario::PerceptionBurst;
      } else if (value == "logging-burst") {
        options.scenario = Scenario::LoggingBurst;
      } else {
        return false;
      }
    } else if (key == "--duration-ms") {
      if (!parse_unsigned(value, options.duration_ms)) return false;
    } else if (key == "--seed") {
      if (!parse_unsigned(value, options.seed)) return false;
    } else if (key == "--burst-start-ms") {
      if (!parse_unsigned(value, options.burst_start_ms)) return false;
    } else if (key == "--burst-duration-ms") {
      if (!parse_unsigned(value, options.burst_duration_ms)) return false;
    } else if (key == "--burst-period-ms") {
      if (!parse_unsigned(value, options.burst_period_ms)) return false;
    } else if (key == "--modeled-work-cost-ns") {
      if (!parse_unsigned(value, options.modeled_work_cost_ns)) return false;
    } else {
      return false;
    }
  }
  return is_valid_run_id(options.run_id) && options.duration_ms > 0 &&
         options.duration_ms <= UINT64_MAX / nanoseconds_per_millisecond &&
         options.burst_start_ms <= UINT64_MAX / nanoseconds_per_millisecond &&
         options.burst_duration_ms <= UINT64_MAX / nanoseconds_per_millisecond &&
         options.burst_period_ms > 0 &&
         options.burst_period_ms <= UINT64_MAX / nanoseconds_per_millisecond;
}

std::uint64_t release_count(const Nanoseconds duration_ns, const TaskSpec& task) {
  if (duration_ns <= task.task_phase_offset_ns) return 0;
  return 1 + (duration_ns - task.task_phase_offset_ns - 1) / task.period_ns;
}

std::uint64_t bounded_range_v1(std::mt19937_64& generator,
                               const std::uint64_t inclusive_maximum) {
  const auto bound = inclusive_maximum + 1;
  const auto threshold = (std::uint64_t{0} - bound) % bound;
  auto value = generator();
  while (value < threshold) value = generator();
  return value % bound;
}

bool add_task_releases(const TaskSpec& task, ReleasePlan& plan) {
  const auto count = release_count(plan.duration_ns, task);
  if (count > maximum_jobs - plan.jobs.size()) return false;
  const auto result = generate_releases(task, plan.options.run_id, 0, count);
  const auto* releases = std::get_if<std::vector<JobRelease>>(&result);
  if (releases == nullptr) return false;
  const auto is_burst_task = plan.burst.has_value() &&
                             task.task_id == plan.burst->task_id;
  for (const auto& release : *releases) {
    if (is_burst_task && release.release_ns >= plan.burst->start_ns &&
        release.release_ns < plan.burst->end_ns) {
      continue;
    }
    plan.jobs.push_back(
        {task.task_id, task.period_ns, task.relative_deadline_ns, release.release_ns});
  }
  if (!is_burst_task) return true;
  for (auto release_ns = plan.burst->start_ns; release_ns < plan.burst->end_ns;) {
    if (plan.jobs.size() >= maximum_jobs) return false;
    plan.jobs.push_back(
        {task.task_id, task.period_ns, task.relative_deadline_ns, release_ns});
    if (plan.burst->period_ns >= plan.burst->end_ns - release_ns) break;
    release_ns += plan.burst->period_ns;
  }
  return true;
}

int run(const Options& options) {
  const auto duration_ns = options.duration_ms * nanoseconds_per_millisecond;
  const auto burst_start_ns = options.burst_start_ms * nanoseconds_per_millisecond;
  const auto burst_duration_ns = options.burst_duration_ms * nanoseconds_per_millisecond;
  const auto burst_period_ns = options.burst_period_ms * nanoseconds_per_millisecond;
  const auto needs_burst = options.scenario != Scenario::Steady;
  if (needs_burst &&
      (burst_start_ns >= duration_ns || burst_duration_ns > duration_ns - burst_start_ns)) {
    std::cerr << "burst window must fit inside duration\n";
    return 2;
  }
  std::optional<BurstPlan> burst;
  switch (options.scenario) {
    case Scenario::Steady:
      break;
    case Scenario::PerceptionBurst:
      burst = BurstPlan{"synthetic-ai-adas", burst_start_ns,
                        burst_start_ns + burst_duration_ns, burst_period_ns};
      break;
    case Scenario::LoggingBurst:
      burst = BurstPlan{"logging", burst_start_ns,
                        burst_start_ns + burst_duration_ns, burst_period_ns};
      break;
  }
  const std::array<TaskSpec, 6> tasks{{
      {"simulated-control", 10'000'000, 10'000'000, 0, std::nullopt},
      {"health", 20'000'000, 20'000'000, 0, std::nullopt},
      {"synthetic-ai-adas", 33'000'000, 33'000'000, 0, std::nullopt},
      {"body", 50'000'000, 50'000'000, 0, std::nullopt},
      {"telemetry", 100'000'000, 100'000'000, 0, std::nullopt},
      {"logging", 500'000'000, 500'000'000, 0, std::nullopt},
  }};

  ReleasePlan plan{options, duration_ns, burst, {}};
  for (const auto& task : tasks) {
    if (!add_task_releases(task, plan)) {
      std::cerr << "release generation failed or exceeded the one-million-job limit\n";
      return 2;
    }
  }
  auto& jobs = plan.jobs;
  std::stable_sort(jobs.begin(), jobs.end(), [](const ScheduledJob& left,
                                                const ScheduledJob& right) {
    return left.release_ns < right.release_ns;
  });

  std::mt19937_64 generator{options.seed};
  std::map<std::string, std::uint64_t> sequences;
  VirtualPlant plant;
  std::size_t on_time = 0;
  std::size_t late = 0;
  std::cout << "run_id,task_id,sequence,release_ns,deadline_ns,work_completion_ns,result_delivery_ns,"
               "terminal_status,speed_mps,position_m\n"
            << std::setprecision(12);
  for (const auto& job : jobs) {
    const auto sequence = sequences[job.task_id]++;
    const JobId id{job.task_id, sequence, options.run_id};
    if (job.task_id == "simulated-control") {
      const auto control =
          (static_cast<double>(bounded_range_v1(generator, 2'000)) - 1'000.0) / 1'000.0;
      plant.step(control, static_cast<double>(job.period_ns) / 1'000'000'000.0);
    }
    if (options.modeled_work_cost_ns > UINT64_MAX - job.release_ns ||
        job.relative_deadline_ns > UINT64_MAX - job.release_ns) {
      std::cerr << "modeled timestamp overflow\n";
      return 2;
    }
    const auto deadline_ns = job.release_ns + job.relative_deadline_ns;
    const auto work_completion_ns = job.release_ns + options.modeled_work_cost_ns;
    const auto status = classify_completion(deadline_ns, work_completion_ns);
    if (status == TerminalStatus::CompletedOnTime) ++on_time;
    else ++late;
    std::cout << id.run_id << ',' << id.task_id << ',' << id.sequence << ','
              << job.release_ns << ',' << deadline_ns << ',' << work_completion_ns << ','
              << work_completion_ns << ','
              << (status == TerminalStatus::CompletedOnTime ? "COMPLETED_ON_TIME" : "LATE")
              << ',' << plant.speed_mps << ',' << plant.position_m << '\n';
  }
  const char* scenario_name = "";
  switch (options.scenario) {
    case Scenario::Steady: scenario_name = "Steady"; break;
    case Scenario::PerceptionBurst: scenario_name = "PerceptionBurst"; break;
    case Scenario::LoggingBurst: scenario_name = "LoggingBurst"; break;
    default: scenario_name = "INVALID"; break;
  }
  std::cerr << "evidence_class=MODELED\nscenario=" << scenario_name
            << "\nseed=" << options.seed << "\nrng_algorithm=std::mt19937_64"
            << "\nrng_adapter=bounded-range-v1\nmodeled_work_cost_ns="
            << options.modeled_work_cost_ns << "\nduration_ms=" << options.duration_ms
            << "\nburst_start_ms=" << options.burst_start_ms
            << "\nburst_duration_ms=" << options.burst_duration_ms
            << "\nburst_period_ms=" << options.burst_period_ms
            << "\nsimultaneous_release_order=canonical_task_order"
            << "\noffered_jobs=" << jobs.size()
            << "\ncompleted_on_time=" << on_time << "\nlate=" << late
            << "\nall timestamps are virtual scenario offsets, not AGX measurements\n";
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
