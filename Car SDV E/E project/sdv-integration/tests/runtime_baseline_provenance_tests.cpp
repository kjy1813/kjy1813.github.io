#include "runtime_baseline_provenance.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void check(const bool condition, const std::string& name) {
  if (condition) {
    std::cout << "PASS: " << name << '\n';
  } else {
    std::cerr << "FAIL: " << name << '\n';
    ++failures;
  }
}

}

int main() {
  using zonalsdv::sdv::SchedulingPolicy;
  using zonalsdv::sdv::baseline::Options;
  using zonalsdv::sdv::baseline::initialize_run_bundle;

  const auto test_path = std::filesystem::temp_directory_path() /
                         ("runtime-provenance-test-" + std::to_string(getpid()));
  std::filesystem::remove_all(test_path);

  Options options;
  options.run_id = "provenance-unit";
  options.repetitions = 1;
  options.jobs = 2;
  options.work_iterations = 10;
  options.workers = 1;
  options.queue_capacity = 2;
  options.period_ns = 10'000'000;
  options.relative_deadline_ns = 10'000'000;
  options.policy = SchedulingPolicy::Fifo;
  options.bundle_output_path = test_path.string();

  const std::vector<std::string> argv{
      "runtime_baseline", "quoted\"argument", "backslash\\argument",
      "line\nbreak", std::string{"invalid-utf8-"} + static_cast<char>(0xff)};
  std::string error;
  const auto bundle = initialize_run_bundle(options, argv, error);
  check(bundle.has_value(), "initialize bundle");
  if (bundle.has_value()) {
    std::ifstream input(bundle->manifest_path);
    const std::string manifest{std::istreambuf_iterator<char>{input},
                               std::istreambuf_iterator<char>{}};
    check(manifest.find("\"status\": \"RUNNING\"") != std::string::npos,
          "interrupted execution retains RUNNING status");
    check(manifest.find("quoted\\\"argument") != std::string::npos,
          "quote is JSON escaped");
    check(manifest.find("backslash\\\\argument") != std::string::npos,
          "backslash is JSON escaped");
    check(manifest.find("line\\nbreak") != std::string::npos,
          "newline is JSON escaped");
    check(manifest.find("invalid-utf8-\\u00ff") != std::string::npos,
          "non-UTF-8 byte is JSON escaped");
    check(manifest.find("696e76616c69642d757466382dff") !=
              std::string::npos,
          "exact argv bytes are retained as hexadecimal");
  } else {
    std::cerr << error << '\n';
  }

  std::filesystem::remove_all(test_path);
  return failures == 0 ? 0 : 1;
}
