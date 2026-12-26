#include "mapping_solver_bridge_timing.hpp"

#include <cstdint>
#include <iostream>
#include <optional>

namespace {

using zonalsdv::ee::solver_bridge::remaining_algorithm_time_ns;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_setup_time_is_subtracted_from_end_to_end_budget() {
  const auto remaining = remaining_algorithm_time_ns(
      30'000'000, std::optional<std::uint64_t>{10'000'000}, 7'000'000);

  check(remaining == 3'000'000,
        "end-to-end setup time reduces the algorithm wall budget");
}

void test_inner_budget_remains_the_tighter_limit() {
  const auto remaining = remaining_algorithm_time_ns(
      2'000'000, std::optional<std::uint64_t>{10'000'000}, 7'000'000);

  check(remaining == 2'000'000,
        "existing inner wall limit remains effective in end-to-end mode");
}

void test_expired_budget_allows_no_algorithm_time() {
  const auto remaining = remaining_algorithm_time_ns(
      30'000'000, std::optional<std::uint64_t>{10'000'000}, 10'000'000);

  check(remaining == 0,
        "expired end-to-end budget does not start search with a fresh budget");
}

}

int main() {
  test_setup_time_is_subtracted_from_end_to_end_budget();
  test_inner_budget_remains_the_tighter_limit();
  test_expired_budget_allows_no_algorithm_time();
  return failures == 0 ? 0 : 1;
}
