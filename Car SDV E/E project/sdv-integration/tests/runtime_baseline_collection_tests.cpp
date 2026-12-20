#include "runtime_baseline_collection.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using zonalsdv::common::JobId;
using zonalsdv::common::JobRelease;
using zonalsdv::common::TerminalOutcome;
using zonalsdv::common::TerminalStatus;
using zonalsdv::sdv::RuntimeCounts;
using zonalsdv::sdv::baseline::CompletionRecord;
using zonalsdv::sdv::baseline::RunCollection;
using zonalsdv::sdv::baseline::finalize_run;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

CompletionRecord record(const std::uint64_t sequence) {
  CompletionRecord value;
  value.release = JobRelease{JobId{"control", sequence, "collection-run"},
                             1, 100, std::nullopt};
  value.actual_release_ns = 1;
  return value;
}

TerminalOutcome outcome(const std::uint64_t sequence) {
  return TerminalOutcome{JobId{"control", sequence, "collection-run"},
                         TerminalStatus::CompletedOnTime, std::nullopt,
                         10, 10, 10};
}

void test_duplicate_terminal_identity_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  records.emplace_back(record(1));
  RunCollection collection{
      "collection-run", 2, false, 1, std::move(records),
      {{{"control", 0}, 0}, {{"control", 1}, 1}},
      {outcome(0), outcome(0)}, {}, {}, RuntimeCounts{}};
  check(!finalize_run(std::move(collection)).has_value(),
        "duplicate terminal identity fails collection closed");
}

void test_invalid_clock_interval_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  RunCollection collection{
      "collection-run", 1, false,
      std::numeric_limits<std::uint64_t>::max(), std::move(records),
      {{{"control", 0}, 0}}, {outcome(0)}, {}, {}, RuntimeCounts{}};
  check(!finalize_run(std::move(collection)).has_value(),
        "invalid collection clock interval fails closed");
}

void test_invalid_terminal_clock_fails_closed() {
  std::vector<std::optional<CompletionRecord>> records;
  records.emplace_back(record(0));
  auto invalid_outcome = outcome(0);
  invalid_outcome.terminal_ns = 0;
  RunCollection collection{
      "collection-run", 1, false, 1, std::move(records),
      {{{"control", 0}, 0}}, {invalid_outcome}, {}, {}, RuntimeCounts{}};
  check(!finalize_run(std::move(collection)).has_value(),
        "terminal timestamp before actual release fails collection closed");
}

}

int main() {
  test_duplicate_terminal_identity_fails_closed();
  test_invalid_clock_interval_fails_closed();
  test_invalid_terminal_clock_fails_closed();
  return failures == 0 ? 0 : 1;
}
