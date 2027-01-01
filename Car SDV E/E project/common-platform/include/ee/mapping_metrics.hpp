#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee {

struct CapacityMetric {
  std::uint64_t observed_value{};
  std::uint64_t capacity_value{};
  std::uint64_t utilization_ppm{};
  bool observed_value_overflow{};
  std::optional<std::int64_t> headroom_value;
  std::optional<std::int64_t> headroom_ppm;
};

struct NodeScenarioCpuMetric {
  std::string scenario_id;
  std::string node_id;
  CapacityMetric cpu;
};

struct NodeMemoryMetric {
  std::string node_id;
  CapacityMetric memory;
};

struct LinkScenarioTrafficMetric {
  std::string scenario_id;
  std::string link_id;
  CapacityMetric traffic;
};

struct EdgeScenarioTrafficMetric {
  std::string scenario_id;
  std::string edge_id;
  std::string source_node_id;
  std::string destination_node_id;
  std::uint64_t payload_demand_bytes_per_second{};
  std::uint64_t inter_node_bytes_per_second{};
  std::uint64_t routed_link_bytes_per_second{};
  std::size_t route_hop_count{};
  bool routed_link_bytes_overflow{};
};

struct ScenarioHeadroomMetric {
  std::string scenario_id;
  std::optional<std::int64_t> minimum_cpu_headroom_ppm;
  std::optional<std::int64_t> minimum_memory_headroom_ppm;
  std::optional<std::int64_t> minimum_link_headroom_ppm;
  std::optional<std::int64_t> minimum_resource_headroom_ppm;
  std::uint64_t inter_node_bytes_per_second{};
  std::uint64_t routed_link_bytes_per_second{};
  bool inter_node_bytes_overflow{};
  bool routed_link_bytes_overflow{};
};

struct MappingMetrics {
  std::vector<NodeScenarioCpuMetric> node_cpu;
  std::vector<NodeMemoryMetric> node_memory;
  std::vector<LinkScenarioTrafficMetric> link_traffic;
  std::vector<EdgeScenarioTrafficMetric> edge_traffic;
  std::vector<ScenarioHeadroomMetric> scenario_headroom;
};

}
