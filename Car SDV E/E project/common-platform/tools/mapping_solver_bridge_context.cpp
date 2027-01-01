#include "mapping_solver_bridge_options.hpp"
#include "mapping_solver_bridge_generated.hpp"
#include "mapping_benchmark_source_revision.hpp"

#include <cstddef>
#include <ostream>

namespace zonalsdv::ee::solver_bridge {

void write_fixture_context(const Options& options,
                           const MappingSolverInput& input,
                           std::ostream& output) {
  if (options.diversified.has_value()) {
    write_diversified_context(*options.diversified, input, output);
    return;
  }
  if (!options.size_controlled.has_value()) return;
  const auto& config = *options.size_controlled;
  std::size_t route_count = 0;
  for (const auto& routes : input.route_candidates) {
    route_count += routes.candidates.size();
  }
  output << ",\"fixture_config\":{\"name\":\"sized-v1\""
         << ",\"function_count\":" << config.function_count
         << ",\"node_count\":" << input.problem.nodes.size()
         << ",\"edge_count\":" << input.problem.edges.size()
         << ",\"link_count\":" << input.problem.links.size()
         << ",\"route_candidate_count\":" << route_count
         << ",\"partition\":\""
         << solver_fixture::partition_name(config.partition)
         << "\",\"seed\":" << config.seed
         << ",\"rng_algorithm\":\"std::mt19937_64\""
         << ",\"rng_adapter\":\"bounded-range-v1\""
         << '}';
}

void write_source_provenance(std::ostream& output) {
  output << ",\"source_revision\":\"" << ZONALSDV_SOURCE_REVISION << '"'
         << ",\"source_revision_capture\":\"build-time\""
         << ",\"source_revision_scope\":\"common-platform source tree\"";
}

}
