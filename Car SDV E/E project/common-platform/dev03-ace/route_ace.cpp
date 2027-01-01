#include "route_ace.hpp"
#include "mapping_validator_internal.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace zonalsdv::ee::dev03 {
RouteEngine::RouteEngine(MappingProblem problem, FunctionMapping initial, RouteOptions options)
    : problem_(std::move(problem)), non_link_problem_(problem_), ir_(problem_), mapping_(std::move(initial)), options_(options),
      report_(validate_mapping(problem_, mapping_)) {
  non_link_problem_.edges.clear();
  model_valid_ = report_.status != MappingValidationStatus::InvalidModel;
  supported_ = model_valid_ && compile();
  if (supported_ && options_.nonlink.enabled()) nonlink_ = NonlinkProgram::create(problem_, options_.nonlink);
  if (supported_) state_ = make_state(mapping_, true);
}

bool RouteEngine::compile() {
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  for (const auto& scenario : problem_.scenarios) {
    std::uint64_t total = 0;
    std::vector<std::uint64_t> values;
    for (const auto& edge : problem_.edges) {
      const auto rate = std::find_if(edge.rates.begin(), edge.rates.end(),
          [&](const auto& item) { return item.scenario_id == scenario.id; });
      if (rate == edge.rates.end() || rate->messages_denominator == 0 ||
          (edge.payload_bytes != 0 && rate->messages_numerator > maximum / edge.payload_bytes)) return false;
      const auto product = edge.payload_bytes * rate->messages_numerator;
      const auto value = product / rate->messages_denominator + (product % rate->messages_denominator != 0 ? 1 : 0);
      if (value > maximum - total) return false;
      total += value;
      values.push_back(value);
    }
    traffic_.push_back(std::move(values));
  }
  return true;
}

std::optional<RouteEngine::State> RouteEngine::make_state(const FunctionMapping& mapping, bool calculate_loads) const {
  detail::ValidationContext context(problem_, mapping);
  detail::validate_mapping_shape(context);
  if (!context.mapping_issues.empty()) return std::nullopt;
  State state;
  for (const auto node : context.node_by_function) state.nodes.push_back(*node);
  state.loads.assign(problem_.scenarios.size(), std::vector<std::uint64_t>(problem_.links.size(), 0));
  for (std::size_t edge = 0; edge < problem_.edges.size(); ++edge) {
    std::vector<std::size_t> links;
    for (const auto& id : context.route_by_edge[edge]->link_ids) {
      const auto link = detail::find_id_index(problem_.links, id);
      links.push_back(link);
      if (calculate_loads) {
        for (std::size_t scenario = 0; scenario < traffic_.size(); ++scenario)
          state.loads[scenario][link] += traffic_[scenario][edge];
      }
    }
    state.routes.push_back(std::move(links));
  }
  if (calculate_loads && nonlink_) state.nonlink = nonlink_->initial(state.nodes);
  return state;
}

MappingValidationReport RouteEngine::non_link_report(const State& state) const {
  FunctionMapping unused;
  detail::ValidationContext context(non_link_problem_, unused);
  for (std::size_t function = 0; function < state.nodes.size(); ++function)
    context.node_by_function[function] = state.nodes[function];
  detail::validate_feasibility(context);
  const auto status = context.feasibility_issues.empty() ? MappingValidationStatus::Feasible
                                                         : MappingValidationStatus::InfeasibleMapping;
  return {status, std::move(context.feasibility_issues)};
}

MappingValidationReport RouteEngine::render(const Loads& loads, const MappingValidationReport& base) const {
  std::vector<MappingIssue> issues;
  for (const auto& issue : base.issues)
    if (!issue.scenario_id) issues.push_back(issue);
  for (std::size_t scenario = 0; scenario < problem_.scenarios.size(); ++scenario) {
    for (const auto& issue : base.issues)
      if (issue.scenario_id && *issue.scenario_id == problem_.scenarios[scenario].id &&
          issue.code != MappingIssueCode::LinkBandwidthExceeded) issues.push_back(issue);
    for (std::size_t link = 0; link < problem_.links.size(); ++link)
      if (loads[scenario][link] > problem_.links[link].bandwidth_bytes_per_second)
        issues.push_back({MappingIssueCode::LinkBandwidthExceeded, problem_.links[link].id,
                          problem_.scenarios[scenario].id, loads[scenario][link],
                          problem_.links[link].bandwidth_bytes_per_second});
  }
  return {issues.empty() ? MappingValidationStatus::Feasible : MappingValidationStatus::InfeasibleMapping,
          std::move(issues)};
}

Result RouteEngine::evaluate(FunctionMapping candidate) {
  auto next = supported_ ? make_state(candidate, false) : std::nullopt;
  auto plan = Plan::FullFallback;
  if (options_.incremental && state_ && next && (!options_.nonlink.enabled() || nonlink_)) {
    std::vector<std::size_t> changed;
    std::vector<std::size_t> changed_functions;
    for (std::size_t function = 0; function < next->nodes.size(); ++function)
      if (next->nodes[function] != state_->nodes[function]) changed_functions.push_back(function);
    for (std::size_t edge = 0; edge < next->routes.size(); ++edge)
      if (next->routes[edge] != state_->routes[edge]) changed.push_back(edge);
    const auto closure = ir_.closure(changed_functions, changed);
    if (!options_.adaptive || closure.edges.size() <= next->routes.size() / 2) {
      next->loads = state_->loads;
      if (options_.fusion) {
        for (std::size_t scenario = 0; scenario < traffic_.size(); ++scenario) {
          for (const auto edge : closure.edges) for (const auto link : state_->routes[edge])
            next->loads[scenario][link] -= traffic_[scenario][edge];
          for (const auto edge : closure.edges) for (const auto link : next->routes[edge])
            next->loads[scenario][link] += traffic_[scenario][edge];
        }
      } else {
        for (const auto edge : closure.edges) for (const auto link : state_->routes[edge])
          for (std::size_t scenario = 0; scenario < traffic_.size(); ++scenario)
            next->loads[scenario][link] -= traffic_[scenario][edge];
        for (const auto edge : closure.edges) for (const auto link : next->routes[edge])
          for (std::size_t scenario = 0; scenario < traffic_.size(); ++scenario)
            next->loads[scenario][link] += traffic_[scenario][edge];
      }
      plan = Plan::Incremental;
    }
  }
  if (plan == Plan::FullFallback && next) next = make_state(candidate, true);
  NonlinkWork work;
  auto nonlink_plan = options_.nonlink.enabled() ? NonlinkPlan::FullFallback : NonlinkPlan::Disabled;
  auto fallback_reason = NonlinkFallbackReason::None;
  if (options_.nonlink.enabled() && plan == Plan::FullFallback) {
    if (!model_valid_) fallback_reason = NonlinkFallbackReason::InvalidModel;
    else if (!supported_) fallback_reason = NonlinkFallbackReason::RouteBounds;
    else if (!nonlink_) fallback_reason = NonlinkFallbackReason::NonlinkBounds;
    else if (!next) fallback_reason = NonlinkFallbackReason::CandidateShape;
    else if (!state_) fallback_reason = NonlinkFallbackReason::NoState;
    else fallback_reason = NonlinkFallbackReason::Policy;
  }
  MappingValidationReport validation;
  if (plan == Plan::Incremental) {
    if (nonlink_) {
      next->nonlink = nonlink_->transition(*state_->nonlink, next->nodes, work);
      validation = render(next->loads, nonlink_->render(*next->nonlink));
      nonlink_plan = NonlinkPlan::Incremental;
    } else {
      validation = render(next->loads, next->nodes == state_->nodes ? report_ : non_link_report(*next));
    }
  } else {
    validation = validate_mapping(problem_, candidate);
  }
  pending_ = Pending{std::move(candidate), validation, std::move(next)};
  return {std::move(validation), plan, nonlink_plan, work, fallback_reason};
}
bool RouteEngine::commit() {
  if (!pending_) return false;
  mapping_ = std::move(pending_->mapping); report_ = std::move(pending_->report);
  state_ = std::move(pending_->state); pending_.reset(); return true;
}
void RouteEngine::rollback() { pending_.reset(); }
}
