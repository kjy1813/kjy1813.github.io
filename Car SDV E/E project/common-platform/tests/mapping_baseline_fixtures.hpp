#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <string>

namespace mapping_test {

inline zonalsdv::ee::MappingProblem make_cost_problem() {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"steady"}, {"burst"}};
  problem.nodes = {
      {"zone-a", 800'000, 128, {"can-fd"}, {"front"}, "fault-a"},
      {"zone-b", 800'000, 128, {"ethernet"}, {"rear"}, "fault-b"},
  };
  problem.functions = {
      {"brake-control", 400'000, 32, {"zone-a"}, {"can-fd"}, "front",
       {{"steady", 1'000'000}, {"burst", 500'000}},
       {{"steady", "zone-a", 100'000}, {"burst", "zone-a", 200'000}}},
      {"camera", 400'000, 48, {"zone-b"}, {"ethernet"}, "rear",
       {{"steady", 1'000'000}, {"burst", 500'000}},
       {{"steady", "zone-b", 100'000}, {"burst", "zone-b", 200'000}}},
  };
  problem.edges = {
      {"brake-to-camera", "brake-control", "camera", 16,
       {{"steady", 100, 1}, {"burst", 500, 1}}},
  };
  problem.links = {{"link-a-b", "zone-a", "zone-b", 20'000}};
  return problem;
}

inline zonalsdv::ee::FunctionMapping make_cost_mapping() {
  return {{{"brake-control", "zone-a"}, {"camera", "zone-b"}},
          {{"brake-to-camera", {"link-a-b"}}}};
}

inline zonalsdv::ee::MappingProblem make_greedy_problem() {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"nominal"}};
  problem.nodes = {
      {"node-a", 1'000'000, 100, {}, {}, "fault-a"},
      {"node-b", 1'000'000, 100, {}, {}, "fault-b"},
  };
  problem.functions = {
      {"producer", 1'000'000, 10, {"node-a", "node-b"}, {}, "",
       {{"nominal", 1'000'000}},
       {{"nominal", "node-a", 200'000},
        {"nominal", "node-b", 200'000}}},
      {"consumer", 1'000'000, 10, {"node-a", "node-b"}, {}, "",
       {{"nominal", 1'000'000}},
       {{"nominal", "node-a", 200'000},
        {"nominal", "node-b", 200'000}}},
  };
  problem.edges = {
      {"data", "producer", "consumer", 100, {{"nominal", 100, 1}}},
  };
  problem.links = {
      {"a-b", "node-a", "node-b", 100'000},
      {"b-a", "node-b", "node-a", 100'000},
  };
  return problem;
}

inline zonalsdv::ee::MappingProblem make_alternate_route_problem() {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"nominal"}};
  problem.nodes = {
      {"node-a", 1'000'000, 100, {}, {}, "fault-a"},
      {"node-b", 1'000'000, 100, {}, {}, "fault-b"},
      {"node-c", 1'000'000, 100, {}, {}, "fault-c"},
  };
  problem.functions = {
      {"producer", 1'000'000, 10, {"node-a"}, {}, "",
       {{"nominal", 1'000'000}}, {{"nominal", "node-a", 100'000}}},
      {"consumer", 1'000'000, 10, {"node-b"}, {}, "",
       {{"nominal", 1'000'000}}, {{"nominal", "node-b", 100'000}}},
  };
  problem.edges = {
      {"data", "producer", "consumer", 100, {{"nominal", 1, 1}}},
  };
  problem.links = {
      {"direct", "node-a", "node-b", 50},
      {"via-c-1", "node-a", "node-c", 100},
      {"via-c-2", "node-c", "node-b", 100},
  };
  return problem;
}

inline zonalsdv::ee::MappingProblem make_detailed_metrics_problem() {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"nominal"}, {"burst"}};
  problem.nodes = {
      {"node-a", 1'000'000, 100, {}, {}, "fault-a"},
      {"node-b", 1'000'000, 100, {}, {}, "fault-b"},
      {"node-c", 1'000'000, 100, {}, {}, "fault-c"},
  };
  problem.functions = {
      {"producer", 500'000, 10, {"node-a"}, {}, "",
       {{"nominal", 1'000'000}, {"burst", 500'000}},
       {{"nominal", "node-a", 100'000}, {"burst", "node-a", 200'000}}},
      {"local", 500'000, 10, {"node-a"}, {}, "",
       {{"nominal", 1'000'000}, {"burst", 500'000}},
       {{"nominal", "node-a", 50'000}, {"burst", "node-a", 50'000}}},
      {"consumer", 500'000, 10, {"node-b"}, {}, "",
       {{"nominal", 1'000'000}, {"burst", 500'000}},
       {{"nominal", "node-b", 100'000}, {"burst", "node-b", 200'000}}},
  };
  problem.edges = {
      {"remote-data", "producer", "consumer", 100,
       {{"nominal", 1, 1}, {"burst", 2, 1}}},
      {"local-data", "producer", "local", 50,
       {{"nominal", 1, 1}, {"burst", 2, 1}}},
  };
  problem.links = {
      {"a-c", "node-a", "node-c", 1'000},
      {"c-b", "node-c", "node-b", 1'000},
  };
  return problem;
}

inline zonalsdv::ee::FunctionMapping make_detailed_metrics_mapping() {
  return {{{"producer", "node-a"},
           {"local", "node-a"},
           {"consumer", "node-b"}},
          {{"remote-data", {"a-c", "c-b"}}, {"local-data", {}}}};
}

inline zonalsdv::ee::MappingProblem make_shared_eight_function_problem(
    const std::string& prefix, const std::size_t node_count,
    const bool zonal_assignment) {
  zonalsdv::ee::MappingProblem problem;
  problem.scenarios = {{"nominal"}, {"burst"}};
  const auto cpu_capacity = 4'000'000 / node_count;
  const auto memory_capacity = 512 / node_count;
  for (std::size_t node_index = 0; node_index < node_count; ++node_index) {
    const auto node_id = prefix + "-node-" + std::to_string(node_index);
    problem.nodes.push_back({node_id, cpu_capacity, memory_capacity, {}, {},
                             prefix + "-fault-" + std::to_string(node_index)});
  }
  for (std::size_t function_index = 0; function_index < 8; ++function_index) {
    const auto node_index = zonal_assignment ? function_index % node_count
                                             : function_index * node_count / 8;
    const auto node_id = problem.nodes[node_index].id;
    problem.functions.push_back(
        {"shared-function-" + std::to_string(function_index), 500'000, 32,
         {node_id}, {}, "", {{"nominal", 1'000'000}, {"burst", 500'000}},
         {{"nominal", node_id, 100'000}, {"burst", node_id, 150'000}}});
  }
  for (std::size_t edge_index = 0; edge_index + 1 < 8; ++edge_index) {
    problem.edges.push_back(
        {"shared-edge-" + std::to_string(edge_index),
         problem.functions[edge_index].id, problem.functions[edge_index + 1].id,
         32, {{"nominal", 100, 1}, {"burst", 200, 1}}});
  }
  for (std::size_t source = 0; source < node_count; ++source) {
    for (std::size_t destination = 0; destination < node_count; ++destination) {
      if (source == destination) continue;
      problem.links.push_back(
          {prefix + "-link-" + std::to_string(source) + "-" +
               std::to_string(destination),
           problem.nodes[source].id, problem.nodes[destination].id, 100'000});
    }
  }
  return problem;
}

inline bool same_mapping(const zonalsdv::ee::FunctionMapping& left,
                         const zonalsdv::ee::FunctionMapping& right) {
  if (left.assignments.size() != right.assignments.size() ||
      left.routes.size() != right.routes.size()) {
    return false;
  }
  for (std::size_t index = 0; index < left.assignments.size(); ++index) {
    if (left.assignments[index].function_id != right.assignments[index].function_id ||
        left.assignments[index].node_id != right.assignments[index].node_id) {
      return false;
    }
  }
  for (std::size_t index = 0; index < left.routes.size(); ++index) {
    if (left.routes[index].edge_id != right.routes[index].edge_id ||
        left.routes[index].link_ids != right.routes[index].link_ids) {
      return false;
    }
  }
  return true;
}

}
