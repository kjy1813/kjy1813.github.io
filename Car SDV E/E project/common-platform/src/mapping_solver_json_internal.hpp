#pragma once

#include "ee/mapping_solver.hpp"

#include <iosfwd>
#include <string_view>

namespace zonalsdv::ee::detail {

void write_json_string(std::ostream& output, std::string_view value);
void write_json_string_array(std::ostream& output,
                             const std::vector<std::string>& values);
void write_json_nodes(const MappingProblem& problem, std::ostream& output);
void write_json_functions(const MappingProblem& problem, std::ostream& output);
void write_json_edges(const MappingProblem& problem, std::ostream& output);
void write_json_links_relations(const MappingProblem& problem,
                                std::ostream& output);

}
