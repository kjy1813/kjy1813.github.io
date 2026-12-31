#pragma once

#include "ee/mapping.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace zonalsdv::ee::detail {

struct ValidationContext {
  const MappingProblem& problem;
  const FunctionMapping& mapping;
  std::unordered_map<std::string, const ScenarioSpec*> scenarios;
  std::unordered_map<std::string, const FunctionSpec*> functions;
  std::unordered_map<std::string, const NodeSpec*> nodes;
  std::unordered_map<std::string, const DependencyEdge*> edges;
  std::unordered_map<std::string, const DirectedLink*> links;
  std::vector<std::optional<std::size_t>> node_by_function;
  std::vector<const EdgeRoute*> route_by_edge;
  std::vector<MappingIssue> model_issues;
  std::vector<MappingIssue> mapping_issues;
  std::vector<MappingIssue> feasibility_issues;

  ValidationContext(const MappingProblem& model, const FunctionMapping& candidate)
      : problem(model),
        mapping(candidate),
        node_by_function(model.functions.size()),
        route_by_edge(model.edges.size()) {}
};

inline void add_issue(std::vector<MappingIssue>& issues, MappingIssue issue) {
  issues.push_back(std::move(issue));
}

template <typename T>
std::size_t find_id_index(const std::vector<T>& values, const std::string_view id) {
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (values[index].id == id) return index;
  }
  return values.size();
}

void validate_model(ValidationContext& context);
void validate_mapping_shape(ValidationContext& context);
void validate_feasibility(ValidationContext& context);
MappingValidationReport validate_mapping_with_valid_model(
    const MappingProblem& problem, const FunctionMapping& mapping);

}
