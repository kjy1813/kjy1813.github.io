#include "runtime_release_plan.hpp"

#include <cstdint>
#include <iostream>
#include <limits>

namespace {

using zonalsdv::sdv::baseline::make_timeline_anchor;
using zonalsdv::sdv::baseline::scheduled_setup_guard_ns;
using zonalsdv::sdv::baseline::setup_completed_before_timeline;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) std::cout << "PASS: " << description << '\n';
  else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_timeline_anchor_reserves_policy_independent_setup_window() {
  const auto anchor = make_timeline_anchor(100);
  check(anchor && *anchor == 100 + scheduled_setup_guard_ns,
        "timeline anchor follows the fixed setup guard");
  check(!make_timeline_anchor(std::numeric_limits<std::uint64_t>::max()),
        "timeline anchor overflow fails closed");
}

void test_setup_gate_accepts_only_completion_before_timeline() {
  check(setup_completed_before_timeline(200, 200),
        "setup completion at the timeline boundary is accepted");
  check(!setup_completed_before_timeline(201, 200),
        "setup completion after the timeline boundary is rejected");
}

}

int main() {
  test_timeline_anchor_reserves_policy_independent_setup_window();
  test_setup_gate_accepts_only_completion_before_timeline();
  return failures == 0 ? 0 : 1;
}
