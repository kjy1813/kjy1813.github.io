#include "ee/mapping_benchmark.hpp"
#include "mapping_benchmark_source_revision.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <sys/utsname.h>

#ifndef ZONALSDV_BUILD_TYPE
#define ZONALSDV_BUILD_TYPE "unspecified"
#endif

namespace {

using zonalsdv::ee::CapacityMetric;
using zonalsdv::ee::benchmark::Fixture;
using zonalsdv::ee::benchmark::RunResult;
using zonalsdv::ee::benchmark::Strategy;

void text(const std::string& value) {
  std::cout << '"';
  for (const auto character : value) {
    if (character == '"' || character == '\\') std::cout << '\\';
    std::cout << character;
  }
  std::cout << '"';
}

void optional_number(const std::optional<std::int64_t>& value) {
  if (value.has_value()) {
    std::cout << *value;
  } else {
    std::cout << "null";
  }
}

void capacity_fields(const CapacityMetric& metric) {
  std::cout << ",\"observed_value\":" << metric.observed_value
            << ",\"capacity_value\":" << metric.capacity_value
            << ",\"utilization_ppm\":" << metric.utilization_ppm
            << ",\"observed_value_overflow\":"
            << (metric.observed_value_overflow ? "true" : "false")
            << ",\"headroom_value\":";
  optional_number(metric.headroom_value);
  std::cout << ",\"headroom_ppm\":";
  optional_number(metric.headroom_ppm);
}

void context(const RunResult& result) {
  std::cout << "\"topology\":";
  text(result.topology_id);
  std::cout << ",\"strategy\":";
  text(zonalsdv::ee::benchmark::strategy_name(result.strategy));
}

void print_metadata() {
  const auto bounds = zonalsdv::ee::benchmark::search_bounds();
  utsname runtime{};
  const auto runtime_available = uname(&runtime) == 0;
  std::cout << "{\"record_type\":\"metadata\",\"schema_version\":1"
            << ",\"fixture_version\":";
  text(zonalsdv::ee::benchmark::fixture_version);
  std::cout << ",\"evidence_class\":\"MODELED_SYNTHETIC_HOST\""
            << ",\"seed\":null,\"rng\":null"
            << ",\"objective_kind\":\"fixed_lexicographic\""
            << ",\"objective_order\":[\"worst_cpu_utilization_ppm\","
               "\"worst_memory_utilization_ppm\","
               "\"worst_link_utilization_ppm\","
               "\"aggregate_routed_traffic_utilization_ppm\"]"
            << ",\"objective_weights\":null"
            << ",\"greedy_path_limit\":"
            << bounds.greedy.maximum_path_exploration_steps
            << ",\"oracle_assignment_limit\":"
            << bounds.exhaustive.maximum_assignment_combinations
            << ",\"oracle_route_limit\":"
            << bounds.exhaustive.maximum_route_combinations
            << ",\"oracle_path_limit\":"
            << bounds.exhaustive.maximum_path_exploration_steps
            << ",\"source_revision\":";
  text(ZONALSDV_SOURCE_REVISION);
  std::cout << ",\"source_revision_capture\":\"build-time\""
            << ",\"source_revision_scope\":\"common-platform source tree\""
            << ",\"compiler\":";
  text(__VERSION__);
  std::cout << ",\"cplusplus\":" << __cplusplus << ",\"build_type\":";
  text(ZONALSDV_BUILD_TYPE);
  std::cout << ",\"runtime_system\":";
  text(runtime_available ? runtime.sysname : "unknown");
  std::cout << ",\"runtime_kernel_release\":";
  text(runtime_available ? runtime.release : "unknown");
  std::cout << ",\"runtime_machine\":";
  text(runtime_available ? runtime.machine : "unknown");
  std::cout << ",\"runtime_clock\":\"std::chrono::steady_clock\""
            << ",\"timing_note\":\"single-call observed host elapsed time; not a performance comparison\""
            << ",\"caveat\":\"synthetic payload-only logical model; no calibrated AGX cost, physical network, independent fault domain, schedulability proof, or architecture superiority claim\"}\n";
}

void print_topology(const Fixture& fixture) {
  std::cout << "{\"record_type\":\"topology\",\"topology\":";
  text(fixture.topology_id);
  std::cout << ",\"description\":";
  text(fixture.topology_description);
  std::cout << ",\"function_count\":" << fixture.problem.functions.size()
            << ",\"edge_count\":" << fixture.problem.edges.size()
            << ",\"scenario_count\":" << fixture.problem.scenarios.size()
            << ",\"node_count\":" << fixture.problem.nodes.size()
            << ",\"directed_link_count\":" << fixture.problem.links.size()
            << ",\"total_cpu_capacity_microcores\":"
            << fixture.total_cpu_capacity_microcores
            << ",\"total_memory_capacity_bytes\":"
            << fixture.total_memory_capacity_bytes
            << ",\"total_directed_link_capacity_bytes_per_second\":"
            << fixture.total_directed_link_capacity_bytes_per_second
            << "}\n";
}

void print_result(const RunResult& result) {
  const auto& candidate = result.candidate;
  std::cout << "{\"record_type\":\"result\",";
  context(result);
  std::cout << ",\"status\":";
  text(zonalsdv::ee::benchmark::candidate_status_name(candidate.status));
  std::cout << ",\"validation_status\":";
  if (candidate.validation.has_value()) {
    text(zonalsdv::ee::benchmark::validation_status_name(
        candidate.validation->status));
  } else {
    std::cout << "null";
  }
  std::cout << ",\"elapsed_ns\":" << result.elapsed_ns
            << ",\"assignment_combinations_evaluated\":"
            << candidate.assignment_combinations_evaluated
            << ",\"route_combinations_evaluated\":"
            << candidate.route_combinations_evaluated
            << ",\"path_exploration_steps\":"
            << candidate.path_exploration_steps
            << ",\"path_exploration_limit_reached\":"
            << (candidate.path_exploration_limit_reached ? "true" : "false")
            << ",\"assignment_space_complete\":"
            << (candidate.assignment_space_complete ? "true" : "false")
            << ",\"routing_space_complete\":"
            << (candidate.routing_space_complete ? "true" : "false");
  if (candidate.cost.has_value()) {
    std::cout << ",\"worst_cpu_utilization_ppm\":"
              << candidate.cost->worst_cpu_utilization_ppm
              << ",\"worst_memory_utilization_ppm\":"
              << candidate.cost->worst_memory_utilization_ppm
              << ",\"worst_link_utilization_ppm\":"
              << candidate.cost->worst_link_utilization_ppm
              << ",\"aggregate_routed_traffic_utilization_ppm\":"
              << candidate.cost->aggregate_routed_traffic_utilization_ppm;
  }
  std::cout << "}\n";
}

void print_mapping(const RunResult& result) {
  if (!result.candidate.mapping.has_value()) return;
  for (const auto& assignment : result.candidate.mapping->assignments) {
    std::cout << "{\"record_type\":\"assignment\",";
    context(result);
    std::cout << ",\"function\":";
    text(assignment.function_id);
    std::cout << ",\"node\":";
    text(assignment.node_id);
    std::cout << "}\n";
  }
  for (const auto& route : result.candidate.mapping->routes) {
    std::cout << "{\"record_type\":\"route\",";
    context(result);
    std::cout << ",\"edge\":";
    text(route.edge_id);
    std::cout << ",\"links\":[";
    for (std::size_t index = 0; index < route.link_ids.size(); ++index) {
      if (index != 0) std::cout << ',';
      text(route.link_ids[index]);
    }
    std::cout << "]}\n";
  }
}

void print_metrics(const RunResult& result) {
  if (!result.metrics.has_value()) return;
  for (const auto& metric : result.metrics->node_cpu) {
    std::cout << "{\"record_type\":\"node_cpu\",";
    context(result);
    std::cout << ",\"scenario\":";
    text(metric.scenario_id);
    std::cout << ",\"node\":";
    text(metric.node_id);
    capacity_fields(metric.cpu);
    std::cout << "}\n";
  }
  for (const auto& metric : result.metrics->node_memory) {
    std::cout << "{\"record_type\":\"node_memory\",";
    context(result);
    std::cout << ",\"node\":";
    text(metric.node_id);
    capacity_fields(metric.memory);
    std::cout << "}\n";
  }
  for (const auto& metric : result.metrics->link_traffic) {
    std::cout << "{\"record_type\":\"link_traffic\",";
    context(result);
    std::cout << ",\"scenario\":";
    text(metric.scenario_id);
    std::cout << ",\"link\":";
    text(metric.link_id);
    capacity_fields(metric.traffic);
    std::cout << "}\n";
  }
  for (const auto& metric : result.metrics->edge_traffic) {
    std::cout << "{\"record_type\":\"edge_traffic\",";
    context(result);
    std::cout << ",\"scenario\":";
    text(metric.scenario_id);
    std::cout << ",\"edge\":";
    text(metric.edge_id);
    std::cout << ",\"source_node\":";
    text(metric.source_node_id);
    std::cout << ",\"destination_node\":";
    text(metric.destination_node_id);
    std::cout << ",\"payload_demand_bytes_per_second\":"
              << metric.payload_demand_bytes_per_second
              << ",\"inter_node_bytes_per_second\":"
              << metric.inter_node_bytes_per_second
              << ",\"routed_link_bytes_per_second\":"
              << metric.routed_link_bytes_per_second
              << ",\"route_hop_count\":" << metric.route_hop_count
              << ",\"routed_link_bytes_overflow\":"
              << (metric.routed_link_bytes_overflow ? "true" : "false")
              << "}\n";
  }
  for (const auto& metric : result.metrics->scenario_headroom) {
    std::cout << "{\"record_type\":\"scenario_headroom\",";
    context(result);
    std::cout << ",\"scenario\":";
    text(metric.scenario_id);
    std::cout << ",\"minimum_cpu_headroom_ppm\":";
    optional_number(metric.minimum_cpu_headroom_ppm);
    std::cout << ",\"minimum_memory_headroom_ppm\":";
    optional_number(metric.minimum_memory_headroom_ppm);
    std::cout << ",\"minimum_link_headroom_ppm\":";
    optional_number(metric.minimum_link_headroom_ppm);
    std::cout << ",\"minimum_resource_headroom_ppm\":";
    optional_number(metric.minimum_resource_headroom_ppm);
    std::cout << ",\"inter_node_bytes_per_second\":"
              << metric.inter_node_bytes_per_second
              << ",\"routed_link_bytes_per_second\":"
              << metric.routed_link_bytes_per_second << "}\n";
  }
}

void usage() {
  std::cerr << "Usage: mapping_benchmark [--help]\n";
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    usage();
    return 0;
  }
  if (argc != 1) {
    usage();
    return 2;
  }
  print_metadata();
  constexpr std::array<Strategy, 4> strategies = {
      Strategy::Manual, Strategy::CapacityAware, Strategy::CommunicationAware,
      Strategy::ExhaustiveOracle};
  for (const auto& fixture : zonalsdv::ee::benchmark::make_fixtures()) {
    print_topology(fixture);
    for (const auto strategy : strategies) {
      const auto result = zonalsdv::ee::benchmark::run(fixture, strategy);
      print_result(result);
      print_mapping(result);
      print_metrics(result);
    }
  }
  return 0;
}
