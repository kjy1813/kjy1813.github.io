#pragma once

#include "ee/mapping_solver.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cfgr_study {
class Fingerprint {
 public:
  void number(std::uint64_t value) {
    for (int index = 0; index < 8; ++index) {
      value_ ^= value & 255U;
      value_ *= 1'099'511'628'211ULL;
      value >>= 8;
    }
  }
  void text(const std::string& value) {
    number(value.size());
    for (const unsigned char character : value) { value_ ^= character; value_ *= 1'099'511'628'211ULL; }
  }
  void texts(const std::vector<std::string>& values) {
    number(values.size());
    for (const auto& value : values) text(value);
  }
  std::uint64_t value() const { return value_; }
 private:
  std::uint64_t value_{14'695'981'039'346'656'037ULL};
};

inline std::uint64_t fingerprint(const zonalsdv::ee::MappingSolverInput& input) {
  Fingerprint hash;
  const auto& problem = input.problem;
  hash.number(problem.scenarios.size());
  for (const auto& scenario : problem.scenarios) hash.text(scenario.id);
  hash.number(problem.nodes.size());
  for (const auto& node : problem.nodes) {
    hash.text(node.id); hash.number(node.cpu_capacity_microcores); hash.number(node.memory_capacity_bytes);
    hash.texts(node.supported_interfaces); hash.texts(node.supported_io_zones); hash.text(node.failure_domain_id);
  }
  hash.number(problem.functions.size());
  for (const auto& function : problem.functions) {
    hash.text(function.id); hash.number(function.relative_deadline_ns); hash.number(function.memory_bytes);
    hash.texts(function.allowed_nodes); hash.texts(function.required_interfaces); hash.text(function.io_zone);
    hash.number(function.periods.size());
    for (const auto& period : function.periods) { hash.text(period.scenario_id); hash.number(period.period_ns); }
    hash.number(function.cpu_costs.size());
    for (const auto& cost : function.cpu_costs) {
      hash.text(cost.scenario_id); hash.text(cost.node_id); hash.number(cost.execution_ns_per_job);
    }
  }
  hash.number(problem.edges.size());
  for (const auto& edge : problem.edges) {
    hash.text(edge.id); hash.text(edge.source_function_id); hash.text(edge.destination_function_id);
    hash.number(edge.payload_bytes); hash.number(edge.rates.size());
    for (const auto& rate : edge.rates) {
      hash.text(rate.scenario_id); hash.number(rate.messages_numerator); hash.number(rate.messages_denominator);
    }
  }
  hash.number(problem.links.size());
  for (const auto& link : problem.links) {
    hash.text(link.id); hash.text(link.source_node_id); hash.text(link.destination_node_id);
    hash.number(link.bandwidth_bytes_per_second);
  }
  hash.number(problem.relations.size());
  for (const auto& relation : problem.relations) {
    hash.number(static_cast<std::uint64_t>(relation.kind)); hash.texts(relation.function_ids);
  }
  hash.number(input.route_candidates.size());
  for (const auto& set : input.route_candidates) {
    hash.text(set.edge_id); hash.number(set.candidates.size());
    for (const auto& route : set.candidates) {
      hash.number(route.source_node_index); hash.number(route.destination_node_index); hash.texts(route.link_ids);
    }
  }
  hash.number(static_cast<std::uint64_t>(input.objective.kind));
  hash.number(input.objective.scenario_weights.size());
  for (const auto& weight : input.objective.scenario_weights) { hash.text(weight.scenario_id); hash.number(weight.weight); }
  hash.number(input.objective.cpu_weight); hash.number(input.objective.traffic_weight);
  hash.number(input.objective.cpu_scale_ppm); hash.number(input.objective.traffic_scale_bytes_per_second);
  return hash.value();
}
}
