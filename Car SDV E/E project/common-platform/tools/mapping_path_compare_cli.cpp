#include "mapping_path_comparison.hpp"
#include "mapping_benchmark_source_revision.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using zonalsdv::ee::path_comparison::ComparisonResult;
using zonalsdv::ee::path_comparison::Config;
using zonalsdv::ee::path_comparison::FixtureKind;
using zonalsdv::ee::path_comparison::MethodResult;
using zonalsdv::ee::path_comparison::RunOrder;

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
  output
      << "Usage: mapping_path_compare [--fixture sparse|dense|no-path|all] "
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

FixtureKind fixture(const std::string_view value) {
  if (value == "sparse") return FixtureKind::Sparse;
  if (value == "dense") return FixtureKind::Dense;
  if (value == "no-path") return FixtureKind::NoPath;
  throw std::invalid_argument("--fixture has an unknown value");
}

RunOrder order(const std::string_view value) {
  if (value == "reference-first") return RunOrder::ReferenceFirst;
  if (value == "bfs-first") return RunOrder::BfsFirst;
  throw std::invalid_argument("--order has an unknown value");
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
      if (!options.all_fixtures) options.config.fixture = fixture(value);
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
      options.config.order = order(value);
    } else {
      throw std::invalid_argument(std::string("unknown option: ") +
                                  std::string(option));
    }
  }
  if (options.config.middle_nodes == 0 ||
      options.config.middle_nodes >
          zonalsdv::ee::path_comparison::maximum_middle_nodes) {
    throw std::invalid_argument("--middle-nodes is outside the fixture bound");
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

void print_metadata() {
  std::cout << "{\"record_type\":\"metadata\",\"schema_version\":1"
            << ",\"current_source_revision\":";
  text(ZONALSDV_SOURCE_REVISION);
  std::cout << ",\"reference_source_commit\":";
  text(zonalsdv::ee::path_comparison::reference_source_commit);
  std::cout << ",\"reference_source_path\":";
  text("common-platform/src/mapping_routing.cpp");
  std::cout << ",\"reference_algorithm\":\"canonical_paths\""
            << ",\"reference_copy\":\"verbatim immutable source copy; safety preflight is outside timed reference call\""
            << ",\"clock\":\"std::chrono::steady_clock\""
            << ",\"timing_note\":\"raw single-call elapsed nanoseconds; no performance gain claim\""
            << ",\"memory_metric\":\"materialized_completed_path_count\""
            << ",\"memory_metric_definition\":\"completed LinkPath vectors retained by each selected-route method; excludes vector capacity, allocator overhead, guard traversal, and other working storage\""
            << ",\"maximum_middle_nodes\":"
            << zonalsdv::ee::path_comparison::maximum_middle_nodes
            << ",\"hard_maximum_reference_paths\":"
            << zonalsdv::ee::path_comparison::maximum_reference_path_limit
            << ",\"hard_maximum_exploration_steps\":"
            << zonalsdv::ee::path_comparison::maximum_exploration_step_limit
            << "}\n";
}

void print_path(const ComparisonResult& result, const MethodResult& method) {
  if (!method.selected_path.has_value()) {
    std::cout << "null";
    return;
  }
  std::cout << '[';
  for (std::size_t index = 0; index < method.selected_path->size(); ++index) {
    if (index != 0) std::cout << ',';
    text(result.problem.links[(*method.selected_path)[index]].id);
  }
  std::cout << ']';
}

void print_method(const ComparisonResult& result, const MethodResult& method,
                  const bool historical_reference) {
  std::cout << "{\"status\":";
  text(zonalsdv::ee::path_comparison::search_status_name(method.status));
  std::cout << ",\"elapsed_ns\":" << method.elapsed_ns
            << ",\"path_exploration_steps\":";
  if (historical_reference) {
    std::cout << "null";
  } else {
    std::cout << method.exploration_steps;
  }
  std::cout << ",\"materialized_completed_path_count\":"
            << method.materialized_completed_path_count
            << ",\"selected_route\":";
  print_path(result, method);
  std::cout << '}';
}

void print_result(const ComparisonResult& result) {
  std::cout << "{\"record_type\":\"comparison\",\"fixture\":";
  text(zonalsdv::ee::path_comparison::fixture_name(result.config.fixture));
  std::cout << ",\"middle_nodes\":" << result.config.middle_nodes
            << ",\"node_count\":" << result.problem.nodes.size()
            << ",\"directed_link_count\":" << result.problem.links.size()
            << ",\"seed\":" << result.config.seed << ",\"order\":";
  text(zonalsdv::ee::path_comparison::run_order_name(result.config.order));
  std::cout << ",\"limits\":{\"maximum_reference_paths\":"
            << result.config.maximum_reference_paths
            << ",\"maximum_guard_steps\":"
            << result.config.maximum_guard_steps
            << ",\"maximum_bfs_steps\":" << result.config.maximum_bfs_steps
            << "},\"reference_guard\":{\"status\":";
  text(zonalsdv::ee::path_comparison::guard_status_name(
      result.reference_guard.status));
  std::cout << ",\"elapsed_ns\":" << result.reference_guard.elapsed_ns
            << ",\"path_exploration_steps\":"
            << result.reference_guard.exploration_steps
            << ",\"completed_paths\":"
            << result.reference_guard.completed_paths
            << "},\"original_reference\":";
  print_method(result, result.original_reference, true);
  std::cout << ",\"bounded_bfs\":";
  print_method(result, result.bounded_bfs, false);
  std::cout << ",\"routes_equivalent\":";
  if (result.routes_equivalent.has_value()) {
    std::cout << (*result.routes_equivalent ? "true" : "false");
  } else {
    std::cout << "null";
  }
  std::cout << ",\"comparison_complete\":"
            << (result.routes_equivalent.has_value() ? "true" : "false")
            << ",\"search_truncated\":"
            << (result.search_truncated ? "true" : "false") << "}\n";
}

}

int main(const int argc, char** argv) {
  try {
    const auto options = parse(argc, argv);
    print_metadata();
    bool mismatch = false;
    constexpr std::array<FixtureKind, 3> fixtures = {
        FixtureKind::Sparse, FixtureKind::Dense, FixtureKind::NoPath};
    for (const auto fixture_kind : fixtures) {
      if (!options.all_fixtures && fixture_kind != options.config.fixture) {
        continue;
      }
      auto config = options.config;
      config.fixture = fixture_kind;
      const auto result = zonalsdv::ee::path_comparison::run(config);
      print_result(result);
      mismatch = mismatch ||
                 (result.routes_equivalent.has_value() &&
                  !*result.routes_equivalent);
    }
    return mismatch ? 1 : 0;
  } catch (const std::invalid_argument& error) {
    if (std::string_view{error.what()}.empty()) return 0;
    std::cerr << "mapping_path_compare: " << error.what() << '\n';
    usage(std::cerr);
    return 2;
  }
}
