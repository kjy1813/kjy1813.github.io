#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

namespace {

enum class Mode { HostControl, Compute, Memory };

struct Config {
  Mode mode;
  std::uint64_t operations;
  std::uint64_t period_ns;
  std::size_t data_bytes;
  std::uint64_t work_ns;
};

std::uint64_t clock_ns(const clockid_t clock_id) {
  timespec value{};
  if (clock_gettime(clock_id, &value) != 0) return 0;
  return static_cast<std::uint64_t>(value.tv_sec) * 1'000'000'000ULL +
         static_cast<std::uint64_t>(value.tv_nsec);
}

bool sleep_until(const std::uint64_t timestamp_ns) {
  const timespec timestamp{static_cast<time_t>(timestamp_ns / 1'000'000'000ULL),
                           static_cast<long>(timestamp_ns % 1'000'000'000ULL)};
  return clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &timestamp, nullptr) == 0;
}

bool parse_unsigned(const std::string_view text, std::uint64_t& value) {
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

const char* mode_name(const Mode mode) {
  switch (mode) {
    case Mode::HostControl: return "matched-host-control";
    case Mode::Compute: return "cpu-compute";
    case Mode::Memory: return "cpu-memory";
  }
  return "invalid";
}

bool parse_config(const int argc, char** argv, Config& config) {
  if (argc != 6) return false;
  const std::string_view mode{argv[1]};
  if (mode == "matched-host-control") config.mode = Mode::HostControl;
  else if (mode == "cpu-compute") config.mode = Mode::Compute;
  else if (mode == "cpu-memory") config.mode = Mode::Memory;
  else return false;
  std::uint64_t period_us = 0;
  std::uint64_t data_mib = 0;
  std::uint64_t work_us = 0;
  if (!parse_unsigned(argv[2], config.operations) ||
      !parse_unsigned(argv[3], period_us) ||
      !parse_unsigned(argv[4], data_mib) ||
      !parse_unsigned(argv[5], work_us)) return false;
  if (config.operations == 0 || config.operations > 1000 || period_us == 0 ||
      period_us > 1'000'000 || data_mib == 0 || data_mib > 256 ||
      work_us == 0 || work_us >= period_us) return false;
  config.period_ns = period_us * 1000;
  config.data_bytes = static_cast<std::size_t>(data_mib) * 1024 * 1024;
  config.work_ns = work_us * 1000;
  return true;
}

int run(const Config& config) {
  std::vector<double> data(config.data_bytes / sizeof(double), 1.0);
  const auto now_ns = clock_ns(CLOCK_MONOTONIC);
  if (now_ns == 0 || now_ns > std::numeric_limits<std::uint64_t>::max() - 50'000'000ULL) return 1;
  const auto origin_ns = now_ns + 50'000'000ULL;
  std::cout << "condition,sequence,scheduled_ns,release_ns,work_end_ns,thread_cpu_ns,units,logical_access_bytes,deadline_overrun\n";
  for (std::uint64_t sequence = 0; sequence < config.operations; ++sequence) {
    const auto scheduled_ns = origin_ns + sequence * config.period_ns;
    if (!sleep_until(scheduled_ns)) return 1;
    const auto release_ns = clock_ns(CLOCK_MONOTONIC);
    const auto cpu_start_ns = clock_ns(CLOCK_THREAD_CPUTIME_ID);
    const auto target_end_ns = scheduled_ns + config.work_ns;
    std::uint64_t units = 0;
    std::uint64_t access_bytes = 0;
    switch (config.mode) {
      case Mode::HostControl:
        if (!sleep_until(target_end_ns)) return 1;
        break;
      case Mode::Compute: {
        double value = data[0];
        do {
          for (std::size_t iteration = 0; iteration < 4096; ++iteration) {
            value = std::fma(value, 1.0000000001, 0.0000000001);
          }
          units += 4096;
        } while (clock_ns(CLOCK_MONOTONIC) < target_end_ns);
        data[0] = value;
        access_bytes = 2 * sizeof(double);
        break;
      }
      case Mode::Memory:
        do {
          for (double& value : data) value += 1.0;
          ++units;
          access_bytes += 2 * config.data_bytes;
        } while (clock_ns(CLOCK_MONOTONIC) < target_end_ns);
        break;
    }
    const auto cpu_end_ns = clock_ns(CLOCK_THREAD_CPUTIME_ID);
    const auto work_end_ns = clock_ns(CLOCK_MONOTONIC);
    if (cpu_end_ns == 0 || work_end_ns == 0) return 1;
    std::cout << mode_name(config.mode) << ',' << sequence << ',' << scheduled_ns << ','
              << release_ns << ',' << work_end_ns << ',' << cpu_end_ns - cpu_start_ns
              << ',' << units << ',' << access_bytes << ','
              << (work_end_ns > scheduled_ns + config.period_ns ? 1 : 0) << '\n';
  }
  std::cerr << "cpu_workload_complete condition=" << mode_name(config.mode)
            << " operations=" << config.operations << " final_sample=" << data[0] << '\n';
  return 0;
}

void print_usage(const char* program) {
  std::cerr << "Usage: " << program
            << " matched-host-control|cpu-compute|cpu-memory OPERATIONS PERIOD_US DATA_MIB WORK_US\n";
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  Config config{};
  if (!parse_config(argc, argv, config)) {
    print_usage(argv[0]);
    return 64;
  }
  return run(config);
}
