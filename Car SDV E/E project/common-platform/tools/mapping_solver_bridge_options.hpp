#pragma once

#include "mapping_solver_fixture.hpp"

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::ee::solver_bridge {

enum class Mode { EmitModel, ValidateCandidate, Oracle, LocalSearch };

struct Options {
  std::string fixture;
  SolverObjectiveKind objective;
  Mode mode;
  std::vector<std::size_t> assignment_nodes;
  std::vector<std::size_t> route_candidates;
  std::uint64_t maximum_assignments{1'000'000};
  std::uint64_t maximum_routes{1'000'000};
  std::uint64_t maximum_candidate_evaluations{1'000'000};
  std::uint64_t maximum_local_search_iterations{1'000};
  std::uint64_t maximum_wall_time_ms{30'000};
  std::optional<solver_fixture::SizeControlledFixtureConfig> size_controlled;
};

void usage(std::ostream& output);

[[nodiscard]] Options parse_options(int argc, char** argv);

[[nodiscard]] MappingSolverInput make_input(const Options& options);

void write_fixture_context(const Options& options,
                           const MappingSolverInput& input,
                           std::ostream& output);

}
