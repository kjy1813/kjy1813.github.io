#include "ee/mapping_benchmark.hpp"
#include "mapping_benchmark_source_revision.hpp"
#include "mapping_greedy_comparison.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using zonalsdv::ee::greedy_comparison::ComparisonResult;
using zonalsdv::ee::greedy_comparison::Config;
using zonalsdv::ee::greedy_comparison::FixtureKind;
using zonalsdv::ee::greedy_comparison::MethodResult;
using zonalsdv::ee::greedy_comparison::MethodStatus;
using zonalsdv::ee::greedy_comparison::RunOrder;

struct CliOptions {
  Config config;
  bool all_fixtures{true};
};

void text(const std::string_view value) {
  std::cout << '"';
  for (const auto character : value) {
    if (character == '"' || character == '\\') std::cout << '\\';
    std::cout << character;
  }
  std::cout << '"';
}

void usage(std::ostream& output) {
  output << "Usage: mapping_greedy_compare [--fixture sparse|dense|all] "
            "[--middle-nodes N] [--seed N] [--max-reference-paths N] "
            "[--max-guard-steps N] [--max-bfs-steps N] "
            "[--order reference-first|bfs-first]\n";
}

std::uint64_t number(const std::string_view value,
                     const std::string_view option) {
  std::uint64_t parsed = 0;
  const auto result =
      std::from_chars(value.data(), value.data() + value.size(), parsed);
  if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) {
    throw std::invalid_argument(std::string(option) + " requires an integer");
  }
  return parsed;
}

CliOptions parse(const int argc, char** argv) {
  CliOptions options;
  for (int index = 1; index < argc; ++index) {
    const std::string_view option{argv[index]};
    if (option == "--help") {
      usage(std::cout);
      throw std::invalid_argument("");
    }
    if (index + 1 == argc) {
      throw std::invalid_argument(std::string(option) + " requires a value");
    }
    const std::string_view value{argv[++index]};
    if (option == "--fixture") {
      options.all_fixtures = value == "all";
      if (!options.all_fixtures) {
        if (value == "sparse") options.config.fixture = FixtureKind::Sparse;
        else if (value == "dense") options.config.fixture = FixtureKind::Dense;
        else throw std::invalid_argument("--fixture has an unknown value");
      }
    } else if (option == "--middle-nodes") {
      const auto parsed = number(value, option);
      if (parsed > std::numeric_limits<std::size_t>::max()) {
        throw std::invalid_argument("--middle-nodes is too large");
      }
      options.config.middle_nodes = static_cast<std::size_t>(parsed);
    } else if (option == "--seed") {
      options.config.seed = number(value, option);
    } else if (option == "--max-reference-paths") {
      options.config.maximum_reference_paths = number(value, option);
    } else if (option == "--max-guard-steps") {
      options.config.maximum_guard_steps = number(value, option);
    } else if (option == "--max-bfs-steps") {
      options.config.maximum_bfs_steps = number(value, option);
    } else if (option == "--order") {
      if (value == "reference-first") {
        options.config.order = RunOrder::ReferenceFirst;
      } else if (value == "bfs-first") {
        options.config.order = RunOrder::BfsFirst;
      } else {
        throw std::invalid_argument("--order has an unknown value");
      }
    } else {
      throw std::invalid_argument(std::string("unknown option: ") +
                                  std::string(option));
    }
  }
  if (options.config.middle_nodes < 4 ||
      options.config.middle_nodes >
          zonalsdv::ee::path_comparison::maximum_middle_nodes) {
    throw std::invalid_argument("--middle-nodes is outside [4,8]");
  }
  if (options.config.maximum_reference_paths >
          zonalsdv::ee::path_comparison::maximum_reference_path_limit ||
      options.config.maximum_guard_steps >
          zonalsdv::ee::path_comparison::maximum_exploration_step_limit ||
      options.config.maximum_bfs_steps >
          zonalsdv::ee::path_comparison::maximum_exploration_step_limit) {
    throw std::invalid_argument("a search limit exceeds the harness hard bound");
  }
  return options;
}

void optional_bool(const std::optional<bool> value) {
  if (!value.has_value()) std::cout << "null";
  else std::cout << (*value ? "true" : "false");
}

void print_mapping(const MethodResult& method) {
  std::cout << ",\"assignments\":[";
  if (method.candidate.mapping.has_value()) {
    for (std::size_t index = 0;
         index < method.candidate.mapping->assignments.size(); ++index) {
      if (index != 0) std::cout << ',';
      const auto& assignment = method.candidate.mapping->assignments[index];
      std::cout << "{\"function\":";
      text(assignment.function_id);
      std::cout << ",\"node\":";
      text(assignment.node_id);
      std::cout << '}';
    }
  }
  std::cout << "],\"routes\":[";
  if (method.candidate.mapping.has_value()) {
    for (std::size_t index = 0; index < method.candidate.mapping->routes.size();
         ++index) {
      if (index != 0) std::cout << ',';
      const auto& route = method.candidate.mapping->routes[index];
      std::cout << "{\"edge\":";
      text(route.edge_id);
      std::cout << ",\"links\":[";
      for (std::size_t link = 0; link < route.link_ids.size(); ++link) {
        if (link != 0) std::cout << ',';
        text(route.link_ids[link]);
      }
      std::cout << "]}";
    }
  }
  std::cout << ']';
}

void print_method(const MethodResult& method, const bool historical_reference) {
  std::cout << "{\"method_status\":";
  text(zonalsdv::ee::greedy_comparison::method_status_name(method.status));
  std::cout << ",\"candidate_status\":";
  if (method.status == MethodStatus::NotRun) std::cout << "null";
  else text(zonalsdv::ee::benchmark::candidate_status_name(
      method.candidate.status));
  std::cout << ",\"validation_status\":";
  if (!method.candidate.validation.has_value()) {
    std::cout << "null";
  } else {
    text(zonalsdv::ee::benchmark::validation_status_name(
        method.candidate.validation->status));
  }
  std::cout << ",\"mapping_wall_elapsed_ns\":"
            << method.mapping_wall_elapsed_ns
            << ",\"routing_elapsed_ns\":" << method.routing_elapsed_ns
            << ",\"validator_evaluator_elapsed_ns\":"
            << method.validation_evaluation_elapsed_ns
            << ",\"route_lookup_calls\":" << method.route_lookup_calls
            << ",\"materialized_completed_path_count\":"
            << method.materialized_completed_path_count
            << ",\"path_exploration_steps\":";
  if (historical_reference) {
    std::cout << "null";
  } else {
    std::cout << method.candidate.path_exploration_steps;
  }
  std::cout << ",\"path_exploration_limit_reached\":"
            << (method.candidate.path_exploration_limit_reached ? "true"
                                                                : "false")
            << ",\"detailed_metrics_available\":"
            << (method.metrics.has_value() ? "true" : "false");
  print_mapping(method);
  std::cout << ",\"objective\":";
  if (!method.candidate.cost.has_value()) {
    std::cout << "null";
  } else {
    const auto& cost = *method.candidate.cost;
    std::cout << "{\"worst_cpu_utilization_ppm\":"
              << cost.worst_cpu_utilization_ppm
              << ",\"worst_memory_utilization_ppm\":"
              << cost.worst_memory_utilization_ppm
              << ",\"worst_link_utilization_ppm\":"
              << cost.worst_link_utilization_ppm
              << ",\"aggregate_routed_traffic_utilization_ppm\":"
              << cost.aggregate_routed_traffic_utilization_ppm << '}';
  }
  std::cout << '}';
}

void print_metadata() {
  std::cout << "{\"record_type\":\"metadata\",\"schema_version\":1"
            << ",\"current_source_revision\":";
  text(ZONALSDV_SOURCE_REVISION);
  std::cout << ",\"reference_source_commit\":";
  text(zonalsdv::ee::path_comparison::reference_source_commit);
  std::cout << ",\"reference_algorithm\":\"canonical_paths\""
            << ",\"changed_variable\":\"route_lookup_strategy_only\""
            << ",\"greedy_strategy\":\"communication-aware\""
            << ",\"objective_kind\":\"existing_fixed_lexicographic\""
            << ",\"objective_order\":[\"worst_cpu_utilization_ppm\",\"worst_memory_utilization_ppm\",\"worst_link_utilization_ppm\",\"aggregate_routed_traffic_utilization_ppm\"]"
            << ",\"reference_guard_scope\":\"all_ordered_node_pairs_before_any_historical_generation\""
            << ",\"guard_excluded_from_mapping_wall_time\":true"
            << ",\"timing_clock\":\"std::chrono::steady_clock\""
            << ",\"timing_instrumentation\":\"shared route callback and shared combined validate_mapping/evaluate_mapping_cost boundary for both methods\""
            << ",\"historical_path_exploration_steps\":null"
            << ",\"timing_note\":\"individual single-call host observations; no performance gain claim\"}\n";
}

void print_result(const ComparisonResult& result) {
  std::cout << "{\"record_type\":\"comparison\",\"fixture\":";
  text(zonalsdv::ee::path_comparison::fixture_name(result.config.fixture));
  std::cout << ",\"middle_nodes\":" << result.config.middle_nodes
            << ",\"node_count\":" << result.problem.nodes.size()
            << ",\"directed_link_count\":" << result.problem.links.size()
            << ",\"function_count\":" << result.problem.functions.size()
            << ",\"edge_count\":" << result.problem.edges.size()
            << ",\"seed\":" << result.config.seed << ",\"order\":";
  text(zonalsdv::ee::path_comparison::run_order_name(result.config.order));
  std::cout << ",\"limits\":{\"maximum_reference_paths\":"
            << result.config.maximum_reference_paths
            << ",\"maximum_guard_steps\":"
            << result.config.maximum_guard_steps
            << ",\"maximum_bfs_steps\":"
            << result.config.maximum_bfs_steps
            << "},\"reference_guard\":{\"status\":";
  text(zonalsdv::ee::path_comparison::guard_status_name(
      result.reference_guard.status));
  std::cout << ",\"elapsed_ns\":" << result.reference_guard.elapsed_ns
            << ",\"path_exploration_steps\":"
            << result.reference_guard.exploration_steps
            << ",\"completed_paths\":"
            << result.reference_guard.completed_paths
            << ",\"node_pairs_checked\":"
            << result.reference_guard.node_pairs_checked
            << "},\"original_reference\":";
  print_method(result.original_reference, true);
  std::cout << ",\"bounded_bfs\":";
  print_method(result.bounded_bfs, false);
  std::cout << ",\"candidate_equivalent\":";
  optional_bool(result.candidate_equivalent);
  std::cout << ",\"assignments_equivalent\":";
  optional_bool(result.assignments_equivalent);
  std::cout << ",\"routes_equivalent\":";
  optional_bool(result.routes_equivalent);
  std::cout << ",\"validation_equivalent\":";
  optional_bool(result.validation_equivalent);
  std::cout << ",\"objective_equivalent\":";
  optional_bool(result.objective_equivalent);
  std::cout << ",\"metrics_equivalent\":";
  optional_bool(result.metrics_equivalent);
  std::cout << ",\"comparison_complete\":"
            << (result.comparison_complete ? "true" : "false")
            << ",\"search_truncated\":"
            << (result.search_truncated ? "true" : "false") << "}\n";
}

}

int main(const int argc, char** argv) {
  try {
    const auto options = parse(argc, argv);
    print_metadata();
    bool mismatch = false;
    for (const auto fixture :
         std::array<FixtureKind, 2>{FixtureKind::Sparse, FixtureKind::Dense}) {
      if (!options.all_fixtures && fixture != options.config.fixture) continue;
      auto config = options.config;
      config.fixture = fixture;
      const auto result = zonalsdv::ee::greedy_comparison::run(config);
      print_result(result);
      mismatch = mismatch ||
                 (result.candidate_equivalent.has_value() &&
                  !*result.candidate_equivalent);
    }
    return mismatch ? 1 : 0;
  } catch (const std::invalid_argument& error) {
    if (std::string_view{error.what()}.empty()) return 0;
    std::cerr << "mapping_greedy_compare: " << error.what() << '\n';
    usage(std::cerr);
    return 2;
  }
}
