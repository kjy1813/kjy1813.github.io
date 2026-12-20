#include "mapping_solver_bridge_timing.hpp"

#include <algorithm>
#include <ostream>

namespace zonalsdv::ee::solver_bridge {
namespace {

const char* budget_enforcement_name(const BudgetEnforcement enforcement) {
  switch (enforcement) {
    case BudgetEnforcement::CooperativeBetweenWorkUnits:
      return "cooperative_between_work_units";
    case BudgetEnforcement::CooperativePreAlgorithmOnly:
      return "cooperative_pre_algorithm_only";
  }
  return "cooperative_pre_algorithm_only";
}

void write_offset(const std::optional<BridgeClock::time_point>& point,
                  const BridgeClock::time_point started,
                  std::ostream& output) {
  if (point.has_value()) {
    output << elapsed_ns(started, *point);
  } else {
    output << "null";
  }
}

}

std::uint64_t elapsed_ns(const BridgeClock::time_point started,
                         const BridgeClock::time_point finished) {
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           finished - started)
                           .count();
  return elapsed > 0 ? static_cast<std::uint64_t>(elapsed) : 0;
}

std::uint64_t remaining_algorithm_time_ns(
    const std::uint64_t inner_limit_ns,
    const std::optional<std::uint64_t> end_to_end_limit,
    const std::uint64_t elapsed_before_algorithm_ns) {
  if (!end_to_end_limit.has_value()) return inner_limit_ns;
  const auto remaining = elapsed_before_algorithm_ns >= *end_to_end_limit
                             ? 0
                             : *end_to_end_limit - elapsed_before_algorithm_ns;
  return std::min(inner_limit_ns, remaining);
}

std::optional<std::uint64_t> end_to_end_limit_ns(
    const std::optional<std::uint64_t> limit_ms) {
  if (!limit_ms.has_value()) return std::nullopt;
  return *limit_ms * 1'000'000;
}

std::uint64_t begin_algorithm(
    BridgeTiming& timing, const std::optional<std::uint64_t> limit_ms,
    const std::uint64_t inner_limit_ns) {
  const auto now = BridgeClock::now();
  const auto elapsed = elapsed_ns(timing.process_started, now);
  const auto end_to_end_limit = end_to_end_limit_ns(limit_ms);
  if (end_to_end_limit.has_value() && elapsed >= *end_to_end_limit) {
    timing.budget_exhausted_before_algorithm = true;
    return 0;
  }
  timing.algorithm_started = now;
  return remaining_algorithm_time_ns(
      inner_limit_ns, end_to_end_limit, elapsed);
}

void finish_algorithm(BridgeTiming& timing) {
  timing.algorithm_finished = BridgeClock::now();
}

void write_timing(const BridgeTiming& timing,
                  const std::optional<std::uint64_t> limit_ms,
                  std::ostream& output) {
  const auto record_ready = BridgeClock::now();
  const auto elapsed_at_record = elapsed_ns(timing.process_started, record_ready);
  const auto limit = end_to_end_limit_ns(limit_ms);
  output << ",\"timing\":{\"clock\":\"steady_clock\""
         << ",\"elapsed_scope\":\"process_start_through_record_construction_excludes_stdout_flush_and_process_teardown\""
         << ",\"elapsed_ns_at_record\":" << elapsed_at_record
         << ",\"requested_end_to_end_budget_ms\":";
  if (limit_ms.has_value()) {
    output << *limit_ms;
  } else {
    output << "null";
  }
  output << ",\"budget_exhausted_before_algorithm\":"
         << (timing.budget_exhausted_before_algorithm ? "true" : "false")
         << ",\"budget_exhausted_at_record\":"
         << (limit.has_value() && elapsed_at_record >= *limit ? "true"
                                                               : "false")
         << ",\"budget_enforcement\":\""
         << budget_enforcement_name(timing.budget_enforcement) << '"'
         << ",\"hard_deadline_guard\":false"
         << ",\"phase_offsets_ns\":{\"process_start\":0,\"options_parsed\":";
  write_offset(timing.options_parsed, timing.process_started, output);
  output << ",\"model_ready\":";
  write_offset(timing.model_ready, timing.process_started, output);
  output << ",\"algorithm_start\":";
  write_offset(timing.algorithm_started, timing.process_started, output);
  output << ",\"algorithm_end\":";
  write_offset(timing.algorithm_finished, timing.process_started, output);
  output << "}}";
}

}
