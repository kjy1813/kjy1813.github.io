#include "mapping_solver_json_internal.hpp"

#include "mapping_validator_internal.hpp"

#include <iomanip>
#include <ostream>

namespace zonalsdv::ee::detail {
namespace {

const char* relation_name(const FunctionRelationKind kind) {
  switch (kind) {
    case FunctionRelationKind::ColocateNode:
      return "colocate_node";
    case FunctionRelationKind::SeparateNode:
      return "separate_node";
    case FunctionRelationKind::SeparateFailureDomain:
      return "separate_failure_domain";
  }
  return "unknown";
}

}

void write_json_string(std::ostream& output, const std::string_view value) {
  output << '"';
  for (const unsigned char byte : value) {
    switch (byte) {
      case '"':
        output << "\\\"";
        break;
      case '\\':
        output << "\\\\";
        break;
      case '\b':
        output << "\\b";
        break;
      case '\f':
        output << "\\f";
        break;
      case '\n':
        output << "\\n";
        break;
      case '\r':
        output << "\\r";
        break;
      case '\t':
        output << "\\t";
        break;
      default:
        if (byte < 0x20U) {
          output << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                 << static_cast<unsigned int>(byte) << std::dec;
        } else {
          output << static_cast<char>(byte);
        }
    }
  }
  output << '"';
}

void write_json_string_array(std::ostream& output,
                             const std::vector<std::string>& values) {
  output << '[';
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index != 0) output << ',';
    write_json_string(output, values[index]);
  }
  output << ']';
}

void write_json_nodes(const MappingProblem& problem, std::ostream& output) {
  output << "\"nodes\":[";
  for (std::size_t index = 0; index < problem.nodes.size(); ++index) {
    if (index != 0) output << ',';
    const auto& node = problem.nodes[index];
    output << "{\"id\":";
    write_json_string(output, node.id);
    output << ",\"cpu_capacity_microcores\":"
           << node.cpu_capacity_microcores << ",\"memory_capacity_bytes\":"
           << node.memory_capacity_bytes << ",\"supported_interfaces\":";
    write_json_string_array(output, node.supported_interfaces);
    output << ",\"supported_io_zones\":";
    write_json_string_array(output, node.supported_io_zones);
    output << ",\"failure_domain_id\":";
    write_json_string(output, node.failure_domain_id);
    output << '}';
  }
  output << ']';
}

void write_json_functions(const MappingProblem& problem, std::ostream& output) {
  output << "\"functions\":[";
  for (std::size_t function_index = 0;
       function_index < problem.functions.size(); ++function_index) {
    if (function_index != 0) output << ',';
    const auto& function = problem.functions[function_index];
    output << "{\"id\":";
    write_json_string(output, function.id);
    output << ",\"relative_deadline_ns\":" << function.relative_deadline_ns
           << ",\"memory_bytes\":" << function.memory_bytes
           << ",\"allowed_node_indices\":[";
    for (std::size_t index = 0; index < function.allowed_nodes.size(); ++index) {
      if (index != 0) output << ',';
      output << find_id_index(problem.nodes, function.allowed_nodes[index]);
    }
    output << "],\"required_interfaces\":";
    write_json_string_array(output, function.required_interfaces);
    output << ",\"io_zone\":";
    write_json_string(output, function.io_zone);
    output << ",\"period_ns\":[";
    for (std::size_t scenario_index = 0;
         scenario_index < problem.scenarios.size(); ++scenario_index) {
      if (scenario_index != 0) output << ',';
      for (const auto& period : function.periods) {
        if (period.scenario_id == problem.scenarios[scenario_index].id) {
          output << period.period_ns;
        }
      }
    }
    output << "],\"cpu_execution_ns\":[";
    for (std::size_t scenario_index = 0;
         scenario_index < problem.scenarios.size(); ++scenario_index) {
      if (scenario_index != 0) output << ',';
      output << '[';
      for (std::size_t node_index = 0; node_index < problem.nodes.size();
           ++node_index) {
        if (node_index != 0) output << ',';
        bool found = false;
        for (const auto& cost : function.cpu_costs) {
          if (cost.scenario_id == problem.scenarios[scenario_index].id &&
              cost.node_id == problem.nodes[node_index].id) {
            output << cost.execution_ns_per_job;
            found = true;
          }
        }
        if (!found) output << "null";
      }
      output << ']';
    }
    output << "]}";
  }
  output << ']';
}

void write_json_edges(const MappingProblem& problem, std::ostream& output) {
  output << "\"edges\":[";
  for (std::size_t edge_index = 0; edge_index < problem.edges.size();
       ++edge_index) {
    if (edge_index != 0) output << ',';
    const auto& edge = problem.edges[edge_index];
    output << "{\"id\":";
    write_json_string(output, edge.id);
    output << ",\"source_function_index\":"
           << find_id_index(problem.functions, edge.source_function_id)
           << ",\"destination_function_index\":"
           << find_id_index(problem.functions, edge.destination_function_id)
           << ",\"payload_bytes\":" << edge.payload_bytes
           << ",\"rates\":[";
    for (std::size_t scenario_index = 0;
         scenario_index < problem.scenarios.size(); ++scenario_index) {
      if (scenario_index != 0) output << ',';
      for (const auto& rate : edge.rates) {
        if (rate.scenario_id == problem.scenarios[scenario_index].id) {
          output << '[' << rate.messages_numerator << ','
                 << rate.messages_denominator << ']';
        }
      }
    }
    output << "]}";
  }
  output << ']';
}

void write_json_links_relations(const MappingProblem& problem,
                                std::ostream& output) {
  output << "\"links\":[";
  for (std::size_t index = 0; index < problem.links.size(); ++index) {
    if (index != 0) output << ',';
    const auto& link = problem.links[index];
    output << "{\"id\":";
    write_json_string(output, link.id);
    output << ",\"source_node_index\":"
           << find_id_index(problem.nodes, link.source_node_id)
           << ",\"destination_node_index\":"
           << find_id_index(problem.nodes, link.destination_node_id)
           << ",\"bandwidth_bytes_per_second\":"
           << link.bandwidth_bytes_per_second << '}';
  }
  output << "],\"relations\":[";
  for (std::size_t index = 0; index < problem.relations.size(); ++index) {
    if (index != 0) output << ',';
    const auto& relation = problem.relations[index];
    output << "{\"kind\":\"" << relation_name(relation.kind)
           << "\",\"function_indices\":[";
    for (std::size_t member = 0; member < relation.function_ids.size();
         ++member) {
      if (member != 0) output << ',';
      output << find_id_index(problem.functions, relation.function_ids[member]);
    }
    output << "]}";
  }
  output << ']';
}

}
