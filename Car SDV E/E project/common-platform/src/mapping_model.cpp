#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <utility>

namespace zonalsdv::ee::detail {
namespace {

template <typename T>
void index_id(const T& value, std::unordered_map<std::string, const T*>& index) {
  if (!value.id.empty()) index.emplace(value.id, &value);
}

bool unique_nonempty_strings(const std::vector<std::string>& values) {
  std::set<std::string> seen;
  for (const auto& value : values) {
    if (value.empty() || !seen.insert(value).second) return false;
  }
  return true;
}

}

void validate_model(ValidationContext& context) {
  if (context.problem.scenarios.empty() || context.problem.functions.empty() ||
      context.problem.nodes.empty()) {
    add_issue(context.model_issues,
              {MappingIssueCode::EmptyModel, "model", std::nullopt, 0, 0});
  }

  const auto check_ids = [&context](const auto& values,
                                    const MappingIssueCode invalid_code,
                                    const MappingIssueCode duplicate_code) {
    std::set<std::string> seen;
    for (const auto& value : values) {
      if (value.id.empty()) {
        add_issue(context.model_issues,
                  {invalid_code, value.id, std::nullopt, 0, 0});
      } else if (!seen.insert(value.id).second) {
        add_issue(context.model_issues,
                  {duplicate_code, value.id, std::nullopt, 0, 0});
      }
    }
  };
  check_ids(context.problem.scenarios, MappingIssueCode::InvalidScenario,
            MappingIssueCode::DuplicateScenarioId);
  check_ids(context.problem.functions, MappingIssueCode::InvalidFunction,
            MappingIssueCode::DuplicateFunctionId);
  check_ids(context.problem.nodes, MappingIssueCode::InvalidNode,
            MappingIssueCode::DuplicateNodeId);
  check_ids(context.problem.edges, MappingIssueCode::InvalidEdge,
            MappingIssueCode::DuplicateEdgeId);
  check_ids(context.problem.links, MappingIssueCode::InvalidLink,
            MappingIssueCode::DuplicateLinkId);

  for (const auto& value : context.problem.scenarios) index_id(value, context.scenarios);
  for (const auto& value : context.problem.functions) index_id(value, context.functions);
  for (const auto& value : context.problem.nodes) index_id(value, context.nodes);
  for (const auto& value : context.problem.edges) index_id(value, context.edges);
  for (const auto& value : context.problem.links) index_id(value, context.links);

  for (const auto& node : context.problem.nodes) {
    if (!unique_nonempty_strings(node.supported_interfaces) ||
        !unique_nonempty_strings(node.supported_io_zones)) {
      add_issue(context.model_issues,
                {MappingIssueCode::InvalidNode, node.id, std::nullopt, 0, 0});
    }
  }

  for (const auto& function : context.problem.functions) {
    if (function.relative_deadline_ns == 0 || function.allowed_nodes.empty() ||
        !unique_nonempty_strings(function.allowed_nodes) ||
        !unique_nonempty_strings(function.required_interfaces)) {
      add_issue(context.model_issues,
                {MappingIssueCode::InvalidFunction, function.id, std::nullopt, 0, 0});
    }
    for (const auto& node_id : function.allowed_nodes) {
      if (context.nodes.find(node_id) == context.nodes.end()) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidFunction, function.id, std::nullopt, 0, 0});
      }
    }

    std::set<std::string> periods;
    for (const auto& period : function.periods) {
      if (context.scenarios.find(period.scenario_id) == context.scenarios.end() ||
          period.period_ns == 0 || period.period_ns > maximum_model_time_ns) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidFunction, function.id,
                   period.scenario_id, period.period_ns, maximum_model_time_ns});
        continue;
      }
      if (!periods.insert(period.scenario_id).second) {
        add_issue(context.model_issues,
                  {MappingIssueCode::DuplicateScenarioPeriod, function.id,
                   period.scenario_id, 0, 0});
      }
      if (function.relative_deadline_ns > period.period_ns) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidFunction, function.id,
                   period.scenario_id, function.relative_deadline_ns,
                   period.period_ns});
      }
    }
    for (const auto& scenario : context.problem.scenarios) {
      if (periods.find(scenario.id) == periods.end()) {
        add_issue(context.model_issues,
                  {MappingIssueCode::MissingScenarioPeriod, function.id,
                   scenario.id, 0, 0});
      }
    }

    std::set<std::pair<std::string, std::string>> costs;
    for (const auto& cost : function.cpu_costs) {
      if (context.scenarios.find(cost.scenario_id) == context.scenarios.end() ||
          context.nodes.find(cost.node_id) == context.nodes.end() ||
          cost.execution_ns_per_job > maximum_model_time_ns ||
          std::find(function.allowed_nodes.begin(), function.allowed_nodes.end(),
                    cost.node_id) == function.allowed_nodes.end()) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidFunction, function.id,
                   cost.scenario_id, cost.execution_ns_per_job,
                   maximum_model_time_ns});
        continue;
      }
      if (!costs.emplace(cost.scenario_id, cost.node_id).second) {
        add_issue(context.model_issues,
                  {MappingIssueCode::DuplicateCpuCost, function.id,
                   cost.scenario_id, 0, 0});
      }
    }
    for (const auto& scenario : context.problem.scenarios) {
      for (const auto& node_id : function.allowed_nodes) {
        if (costs.find({scenario.id, node_id}) == costs.end()) {
          add_issue(context.model_issues,
                    {MappingIssueCode::MissingCpuCost, function.id,
                     scenario.id, 0, 0});
        }
      }
    }
  }

  for (const auto& edge : context.problem.edges) {
    if (context.functions.find(edge.source_function_id) == context.functions.end() ||
        context.functions.find(edge.destination_function_id) == context.functions.end() ||
        edge.source_function_id == edge.destination_function_id) {
      add_issue(context.model_issues,
                {MappingIssueCode::InvalidEdge, edge.id, std::nullopt, 0, 0});
    }
    std::set<std::string> rate_scenarios;
    for (const auto& rate : edge.rates) {
      if (context.scenarios.find(rate.scenario_id) == context.scenarios.end() ||
          rate.messages_denominator == 0) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidEdge, edge.id,
                   rate.scenario_id, rate.messages_denominator, 1});
        continue;
      }
      if (edge.payload_bytes != 0 &&
          rate.messages_numerator >
              std::numeric_limits<std::uint64_t>::max() / edge.payload_bytes) {
        add_issue(context.model_issues,
                  {MappingIssueCode::ArithmeticOverflow, edge.id,
                   rate.scenario_id, rate.messages_numerator, 0});
        continue;
      }
      if (!rate_scenarios.insert(rate.scenario_id).second) {
        add_issue(context.model_issues,
                  {MappingIssueCode::DuplicateScenarioRate, edge.id,
                   rate.scenario_id, 0, 0});
      }
    }
    for (const auto& scenario : context.problem.scenarios) {
      if (rate_scenarios.find(scenario.id) == rate_scenarios.end()) {
        add_issue(context.model_issues,
                  {MappingIssueCode::MissingScenarioRate, edge.id,
                   scenario.id, 0, 0});
      }
    }
  }

  for (const auto& link : context.problem.links) {
    if (context.nodes.find(link.source_node_id) == context.nodes.end() ||
        context.nodes.find(link.destination_node_id) == context.nodes.end() ||
        link.source_node_id == link.destination_node_id ||
        link.bandwidth_bytes_per_second == 0) {
      add_issue(context.model_issues,
                {MappingIssueCode::InvalidLink, link.id, std::nullopt,
                 link.bandwidth_bytes_per_second, 0});
    }
  }

  for (const auto& relation : context.problem.relations) {
    bool valid_kind = false;
    switch (relation.kind) {
      case FunctionRelationKind::ColocateNode:
      case FunctionRelationKind::SeparateNode:
      case FunctionRelationKind::SeparateFailureDomain:
        valid_kind = true;
        break;
      default:
        break;
    }
    if (!valid_kind || relation.function_ids.size() < 2 ||
        !unique_nonempty_strings(relation.function_ids)) {
      add_issue(context.model_issues,
                {MappingIssueCode::InvalidRelation, "relation", std::nullopt, 0, 0});
    }
    for (const auto& function_id : relation.function_ids) {
      if (context.functions.find(function_id) == context.functions.end()) {
        add_issue(context.model_issues,
                  {MappingIssueCode::InvalidRelation, function_id, std::nullopt, 0, 0});
      }
    }
  }
}

}
