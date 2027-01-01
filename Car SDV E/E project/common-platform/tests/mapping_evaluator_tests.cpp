#include "mapping_baseline_fixtures.hpp"

#include "ee/mapping.hpp"

#include <iostream>
#include <limits>

namespace {

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_cost_evaluator_uses_fixed_normalized_units() {
  const auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      mapping_test::make_cost_problem(), mapping_test::make_cost_mapping());
  check(evaluation.validation.feasible() && evaluation.cost.has_value(),
        "cost evaluator accepts a validator-feasible mapping");
  if (!evaluation.cost.has_value()) return;
  check(evaluation.cost->worst_cpu_utilization_ppm == 500'000 &&
            evaluation.cost->worst_memory_utilization_ppm == 375'000 &&
            evaluation.cost->worst_link_utilization_ppm == 400'000 &&
            evaluation.cost->aggregate_routed_traffic_utilization_ppm == 240'000,
        "cost vector reports CPU, RAM, link and routed link-volume in ppm");
}

void test_normalization_rounds_up_and_saturates() {
  auto problem = mapping_test::make_cost_problem();
  problem.nodes[0].memory_capacity_bytes = 3;
  problem.nodes[1].memory_capacity_bytes = 3;
  problem.functions[0].memory_bytes = 1;
  problem.functions[1].memory_bytes = 1;
  auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_cost_mapping());
  check(evaluation.cost.has_value() &&
            evaluation.cost->worst_memory_utilization_ppm == 333'334,
        "non-divisible normalized utilization rounds up conservatively");

  problem.functions[0].memory_bytes =
      std::numeric_limits<std::uint64_t>::max();
  evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_cost_mapping());
  check(evaluation.validation.status ==
                zonalsdv::ee::MappingValidationStatus::InfeasibleMapping &&
            evaluation.cost.has_value() &&
            evaluation.cost->worst_memory_utilization_ppm ==
                std::numeric_limits<std::uint64_t>::max(),
        "well-formed infeasible mappings retain a saturated diagnostic cost");
}

void test_aggregate_traffic_uses_all_modeled_link_capacity() {
  auto problem = mapping_test::make_cost_problem();
  problem.links.push_back({"unused-return", "zone-b", "zone-a", 20'000});
  const auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_cost_mapping());
  check(evaluation.cost.has_value() &&
            evaluation.cost->aggregate_routed_traffic_utilization_ppm == 120'000,
        "aggregate traffic divides link-byte volume by all scenario-link capacity");
}

void test_cost_comparison_is_fixed_lexicographic_order() {
  const zonalsdv::ee::MappingCost reference{10, 20, 30, 40};
  check(zonalsdv::ee::mapping_cost_less({9, 999, 999, 999}, reference) &&
            zonalsdv::ee::mapping_cost_less({10, 19, 999, 999}, reference) &&
            zonalsdv::ee::mapping_cost_less({10, 20, 29, 999}, reference) &&
            zonalsdv::ee::mapping_cost_less({10, 20, 30, 39}, reference) &&
            !zonalsdv::ee::mapping_cost_less(reference, reference),
        "cost comparison orders CPU, RAM, worst-link, then aggregate traffic");
}

void test_detailed_metrics_preserve_raw_units_and_route_volume() {
  const auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      mapping_test::make_detailed_metrics_problem(),
      mapping_test::make_detailed_metrics_mapping());
  check(evaluation.validation.feasible() && evaluation.metrics.has_value(),
        "detailed metrics are available for a feasible mapping");
  if (!evaluation.metrics.has_value()) return;
  const auto& metrics = *evaluation.metrics;

  check(metrics.node_cpu.size() == 6 &&
            metrics.node_cpu[0].scenario_id == "nominal" &&
            metrics.node_cpu[0].node_id == "node-a" &&
            metrics.node_cpu[0].cpu.observed_value == 150'000 &&
            metrics.node_cpu[0].cpu.utilization_ppm == 150'000 &&
            metrics.node_cpu[0].cpu.headroom_value == 850'000 &&
            metrics.node_cpu[3].scenario_id == "burst" &&
            metrics.node_cpu[3].cpu.observed_value == 500'000,
        "per-node CPU exposes scenario load, utilization and raw headroom");

  check(metrics.node_memory.size() == 3 &&
            metrics.node_memory[0].node_id == "node-a" &&
            metrics.node_memory[0].memory.observed_value == 20 &&
            metrics.node_memory[0].memory.utilization_ppm == 200'000 &&
            metrics.node_memory[0].memory.headroom_value == 80,
        "per-node RAM exposes bytes, normalized utilization and headroom");

  check(metrics.link_traffic.size() == 4 &&
            metrics.link_traffic[0].scenario_id == "nominal" &&
            metrics.link_traffic[0].link_id == "a-c" &&
            metrics.link_traffic[0].traffic.observed_value == 100 &&
            metrics.link_traffic[0].traffic.utilization_ppm == 100'000 &&
            metrics.link_traffic[2].scenario_id == "burst" &&
            metrics.link_traffic[2].traffic.observed_value == 200,
        "per-link metrics expose raw bytes per second in every scenario");

  check(metrics.edge_traffic.size() == 4 &&
            metrics.edge_traffic[0].edge_id == "remote-data" &&
            metrics.edge_traffic[0].payload_demand_bytes_per_second == 100 &&
            metrics.edge_traffic[0].inter_node_bytes_per_second == 100 &&
            metrics.edge_traffic[0].routed_link_bytes_per_second == 200 &&
            metrics.edge_traffic[0].route_hop_count == 2 &&
            metrics.edge_traffic[1].edge_id == "local-data" &&
            metrics.edge_traffic[1].payload_demand_bytes_per_second == 50 &&
            metrics.edge_traffic[1].inter_node_bytes_per_second == 0 &&
            metrics.edge_traffic[1].routed_link_bytes_per_second == 0,
        "edge metrics distinguish demand, actual inter-node bytes and hop volume");

  check(metrics.scenario_headroom.size() == 2 &&
            metrics.scenario_headroom[0].scenario_id == "nominal" &&
            metrics.scenario_headroom[0].minimum_cpu_headroom_ppm == 850'000 &&
            metrics.scenario_headroom[0].minimum_memory_headroom_ppm == 800'000 &&
            metrics.scenario_headroom[0].minimum_link_headroom_ppm == 900'000 &&
            metrics.scenario_headroom[0].minimum_resource_headroom_ppm == 800'000 &&
            metrics.scenario_headroom[0].inter_node_bytes_per_second == 100 &&
            metrics.scenario_headroom[0].routed_link_bytes_per_second == 200 &&
            metrics.scenario_headroom[1].minimum_cpu_headroom_ppm == 500'000 &&
            metrics.scenario_headroom[1].minimum_link_headroom_ppm == 800'000 &&
            metrics.scenario_headroom[1].minimum_resource_headroom_ppm == 500'000,
        "per-scenario headroom includes CPU, RAM, link and overall minima");

  check(evaluation.cost.has_value() &&
            evaluation.cost->worst_cpu_utilization_ppm == 500'000 &&
            evaluation.cost->worst_memory_utilization_ppm == 200'000 &&
            evaluation.cost->worst_link_utilization_ppm == 200'000 &&
            evaluation.cost->aggregate_routed_traffic_utilization_ppm == 150'000,
        "detailed metrics preserve the existing aggregate objective");
}

void test_unknown_headroom_marks_overflow_and_zero_capacity() {
  auto problem = mapping_test::make_detailed_metrics_problem();
  problem.functions[0].memory_bytes =
      std::numeric_limits<std::uint64_t>::max();
  auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_detailed_metrics_mapping());
  check(evaluation.metrics.has_value() &&
            evaluation.metrics->node_memory[0].memory.observed_value_overflow &&
            !evaluation.metrics->node_memory[0].memory.headroom_value.has_value() &&
            !evaluation.metrics->node_memory[0].memory.headroom_ppm.has_value() &&
            !evaluation.metrics->scenario_headroom[0]
                 .minimum_memory_headroom_ppm.has_value() &&
            !evaluation.metrics->scenario_headroom[0]
                 .minimum_resource_headroom_ppm.has_value(),
        "overflow saturates raw load and marks dependent headroom UNKNOWN");

  problem = mapping_test::make_detailed_metrics_problem();
  problem.nodes[2].cpu_capacity_microcores = 0;
  problem.nodes[2].memory_capacity_bytes = 0;
  evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_detailed_metrics_mapping());
  check(evaluation.validation.feasible() && evaluation.metrics.has_value() &&
            evaluation.metrics->node_cpu[2].cpu.observed_value == 0 &&
            evaluation.metrics->node_cpu[2].cpu.utilization_ppm == 0 &&
            evaluation.metrics->node_cpu[2].cpu.headroom_value == 0 &&
            !evaluation.metrics->node_cpu[2].cpu.headroom_ppm.has_value() &&
            evaluation.metrics->node_memory[2].memory.headroom_value == 0 &&
            !evaluation.metrics->node_memory[2].memory.headroom_ppm.has_value() &&
            !evaluation.metrics->scenario_headroom[0]
                 .minimum_resource_headroom_ppm.has_value(),
        "zero capacity with zero load keeps raw zero and normalized headroom UNKNOWN");
}

void test_routed_traffic_overflow_is_explicit() {
  auto problem = mapping_test::make_detailed_metrics_problem();
  problem.edges[0].payload_bytes = std::numeric_limits<std::uint64_t>::max();
  problem.edges[0].rates = {{"nominal", 1, 1}, {"burst", 1, 1}};
  problem.links[0].bandwidth_bytes_per_second =
      std::numeric_limits<std::uint64_t>::max();
  problem.links[1].bandwidth_bytes_per_second =
      std::numeric_limits<std::uint64_t>::max();
  const auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      problem, mapping_test::make_detailed_metrics_mapping());
  check(evaluation.validation.feasible() && evaluation.metrics.has_value() &&
            evaluation.metrics->edge_traffic[0].inter_node_bytes_per_second ==
                std::numeric_limits<std::uint64_t>::max() &&
            evaluation.metrics->edge_traffic[0].routed_link_bytes_overflow &&
            evaluation.metrics->edge_traffic[0].routed_link_bytes_per_second ==
                std::numeric_limits<std::uint64_t>::max() &&
            evaluation.metrics->scenario_headroom[0]
                .routed_link_bytes_overflow,
        "multi-hop routed volume saturates and exposes overflow explicitly");
}

void test_invalid_input_has_no_metrics() {
  auto mapping = mapping_test::make_cost_mapping();
  mapping.assignments.pop_back();
  const auto evaluation = zonalsdv::ee::evaluate_mapping_cost(
      mapping_test::make_cost_problem(), mapping);
  check(evaluation.validation.status ==
                zonalsdv::ee::MappingValidationStatus::InvalidMapping &&
            !evaluation.cost.has_value() && !evaluation.metrics.has_value(),
        "invalid mappings expose neither objective nor detailed metrics");
}

}

int main() {
  test_cost_evaluator_uses_fixed_normalized_units();
  test_normalization_rounds_up_and_saturates();
  test_aggregate_traffic_uses_all_modeled_link_capacity();
  test_cost_comparison_is_fixed_lexicographic_order();
  test_detailed_metrics_preserve_raw_units_and_route_volume();
  test_unknown_headroom_marks_overflow_and_zero_capacity();
  test_routed_traffic_overflow_is_explicit();
  test_invalid_input_has_no_metrics();
  return failures == 0 ? 0 : 1;
}
