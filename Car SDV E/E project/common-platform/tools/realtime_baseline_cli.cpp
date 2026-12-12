#include "realtime_baseline.hpp"

#include <charconv>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace {

using zonalsdv::common::tools::RealtimeBaselineOptions;
using zonalsdv::common::tools::run_realtime_baseline;

constexpr std::uint64_t nanoseconds_per_millisecond = 1'000'000;

bool parse_unsigned(const std::string_view value, std::uint64_t& parsed) {
  const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
  return result.ec == std::errc{} && result.ptr == value.data() + value.size();
}

bool valid_run_id(const std::string& run_id) {
  if (run_id.empty()) return false;
  for (const unsigned char character : run_id) {
    const auto alphanumeric = (character >= 'a' && character <= 'z') ||
                              (character >= 'A' && character <= 'Z') ||
                              (character >= '0' && character <= '9');
    if (!alphanumeric && character != '-' && character != '_') return false;
  }
  return true;
}

void print_usage() {
  std::cerr << "Usage: realtime_baseline RUN_ID DURATION_MS WORK_ITERATIONS SEED\n";
}

bool parse_options(const int argc, char** argv, RealtimeBaselineOptions& options) {
  if (argc != 5) return false;
  options.run_id = argv[1];
  return valid_run_id(options.run_id) &&
         parse_unsigned(argv[2], options.duration_ms) && options.duration_ms > 0 &&
         options.duration_ms <= UINT64_MAX / nanoseconds_per_millisecond &&
         parse_unsigned(argv[3], options.work_iterations) &&
         options.work_iterations <= 10'000'000 &&
         parse_unsigned(argv[4], options.seed);
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage();
    return 0;
  }
  RealtimeBaselineOptions options;
  if (!parse_options(argc, argv, options)) {
    print_usage();
    return 2;
  }
  return run_realtime_baseline(options);
}
