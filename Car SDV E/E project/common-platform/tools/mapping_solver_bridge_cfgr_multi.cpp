#include "mapping_solver_bridge_cfgr_multi.hpp"

#include "mapping_solver_json_internal.hpp"

#include <cstddef>
#include <iostream>
#include <optional>
#include <string_view>

namespace zonalsdv::ee::solver_bridge {
namespace {

const char* status_name(const CfgrSearchStatus status) {
  switch (status) {
    case CfgrSearchStatus::CandidateFound:
      return "candidate_found";
    case CfgrSearchStatus::NoFeasibleCandidate:
      return "no_feasible_candidate";
    case CfgrSearchStatus::NoRouteCandidate:
      return "no_route_candidate";
    case CfgrSearchStatus::SearchLimitReached:
      return "search_limit_reached";
    case CfgrSearchStatus::InvalidInput:
      return "invalid_input";
    case CfgrSearchStatus::UnsupportedNumericRange:
      return "unsupported_numeric_range";
    case CfgrSearchStatus::FinalValidationFailed:
      return "final_validation_failed";
  }
  return "invalid_input";
}

const char* availability_name(const CfgrCandidateAvailability availability) {
  switch (availability) {
    case CfgrCandidateAvailability::NoCandidate: return "no_candidate";
    case CfgrCandidateAvailability::VerifiedWithinLimit: return "verified_within_limit";
    case CfgrCandidateAvailability::VerifiedAfterLimit: return "verified_after_limit";
    case CfgrCandidateAvailability::FinalValidationFailed: return "final_validation_failed";
  }
  return "no_candidate";
}

const char* guidance_name(const CfgrConflictGuidance guidance) {
  switch (guidance) {
    case CfgrConflictGuidance::ValidationOnly:
      return "validation_only";
    case CfgrConflictGuidance::StructuralOnly:
      return "structural_only";
    case CfgrConflictGuidance::ValidationAndStructural:
      return "validation_and_structural";
    case CfgrConflictGuidance::Disabled:
      return "disabled";
  }
  return "disabled";
}

const char* conflict_kind_name(const CfgrConflictKind kind) {
  switch (kind) {
    case CfgrConflictKind::ValidationIssue:
      return "validation_issue";
    case CfgrConflictKind::SharedNodeResource:
      return "shared_node_resource";
    case CfgrConflictKind::RouteCoupling:
      return "route_coupling";
  }
  return nullptr;
}

const char* issue_code_name(const MappingIssueCode code) {
  switch (code) {
    case MappingIssueCode::EmptyModel: return "empty_model";
    case MappingIssueCode::InvalidScenario: return "invalid_scenario";
    case MappingIssueCode::DuplicateScenarioId: return "duplicate_scenario_id";
    case MappingIssueCode::InvalidFunction: return "invalid_function";
    case MappingIssueCode::DuplicateFunctionId: return "duplicate_function_id";
    case MappingIssueCode::InvalidNode: return "invalid_node";
    case MappingIssueCode::DuplicateNodeId: return "duplicate_node_id";
    case MappingIssueCode::InvalidEdge: return "invalid_edge";
    case MappingIssueCode::DuplicateEdgeId: return "duplicate_edge_id";
    case MappingIssueCode::InvalidLink: return "invalid_link";
    case MappingIssueCode::DuplicateLinkId: return "duplicate_link_id";
    case MappingIssueCode::InvalidRelation: return "invalid_relation";
    case MappingIssueCode::MissingScenarioPeriod: return "missing_scenario_period";
    case MappingIssueCode::DuplicateScenarioPeriod: return "duplicate_scenario_period";
    case MappingIssueCode::MissingCpuCost: return "missing_cpu_cost";
    case MappingIssueCode::DuplicateCpuCost: return "duplicate_cpu_cost";
    case MappingIssueCode::MissingScenarioRate: return "missing_scenario_rate";
    case MappingIssueCode::DuplicateScenarioRate: return "duplicate_scenario_rate";
    case MappingIssueCode::ArithmeticOverflow: return "arithmetic_overflow";
    case MappingIssueCode::MissingAssignment: return "missing_assignment";
    case MappingIssueCode::DuplicateAssignment: return "duplicate_assignment";
    case MappingIssueCode::UnknownAssignedFunction: return "unknown_assigned_function";
    case MappingIssueCode::UnknownAssignedNode: return "unknown_assigned_node";
    case MappingIssueCode::MissingRoute: return "missing_route";
    case MappingIssueCode::UnexpectedRoute: return "unexpected_route";
    case MappingIssueCode::DuplicateRoute: return "duplicate_route";
    case MappingIssueCode::UnknownRouteEdge: return "unknown_route_edge";
    case MappingIssueCode::UnknownRouteLink: return "unknown_route_link";
    case MappingIssueCode::RouteDiscontinuity: return "route_discontinuity";
    case MappingIssueCode::RouteEndpointMismatch: return "route_endpoint_mismatch";
    case MappingIssueCode::NodeAffinityViolation: return "node_affinity_violation";
    case MappingIssueCode::InterfaceAffinityViolation: return "interface_affinity_violation";
    case MappingIssueCode::IoZoneAffinityViolation: return "io_zone_affinity_violation";
    case MappingIssueCode::ExecutionCostExceedsDeadline:
      return "execution_cost_exceeds_deadline";
    case MappingIssueCode::CpuCapacityExceeded: return "cpu_capacity_exceeded";
    case MappingIssueCode::MemoryCapacityExceeded: return "memory_capacity_exceeded";
    case MappingIssueCode::ColocationViolation: return "colocation_violation";
    case MappingIssueCode::SeparationViolation: return "separation_violation";
    case MappingIssueCode::FailureDomainViolation: return "failure_domain_violation";
    case MappingIssueCode::LinkBandwidthExceeded: return "link_bandwidth_exceeded";
  }
  return nullptr;
}

void print_json_string(const std::string_view value) {
  detail::write_json_string(std::cout, value);
}

void print_validation_report(const std::optional<MappingValidationReport>& report) {
  if (!report.has_value()) {
    std::cout << "null";
    return;
  }
  const char* status = "invalid_model";
  switch (report->status) {
    case MappingValidationStatus::InvalidModel: break;
    case MappingValidationStatus::InvalidMapping: status = "invalid_mapping"; break;
    case MappingValidationStatus::InfeasibleMapping: status = "infeasible_mapping"; break;
    case MappingValidationStatus::Feasible: status = "feasible"; break;
  }
  std::cout << "{\"status\":\"" << status << "\",\"issues\":[";
  for (std::size_t index = 0; index < report->issues.size(); ++index) {
    if (index != 0) std::cout << ',';
    const auto& issue = report->issues[index];
    std::cout << "{\"code\":";
    const auto* code = issue_code_name(issue.code);
    if (code != nullptr) print_json_string(code); else std::cout << "null";
    std::cout << ",\"subject_id\":";
    print_json_string(issue.subject_id);
    std::cout << ",\"scenario_id\":";
    if (issue.scenario_id.has_value()) print_json_string(*issue.scenario_id);
    else std::cout << "null";
    std::cout << ",\"observed_value\":" << issue.observed_value
              << ",\"limit_value\":" << issue.limit_value << '}';
  }
  std::cout << "]}";
}

void print_edges(const std::vector<CfgrConflictEdge>& edges) {
  std::cout << '[';
  for (std::size_t index = 0; index < edges.size(); ++index) {
    if (index != 0) std::cout << ',';
    const auto& edge = edges[index];
    std::cout << "{\"first_function_index\":" << edge.first_function_index
              << ",\"second_function_index\":" << edge.second_function_index
              << ",\"kind\":";
    if (const auto* kind = conflict_kind_name(edge.kind); kind != nullptr)
      print_json_string(kind);
    else
      std::cout << "null";
    std::cout << ",\"issue_code\":";
    if (edge.issue_code.has_value()) {
      if (const auto* issue = issue_code_name(*edge.issue_code); issue != nullptr)
        print_json_string(issue);
      else
        std::cout << "null";
    } else {
      std::cout << "null";
    }
    std::cout << ",\"resource_id\":";
    print_json_string(edge.resource_id);
    std::cout << '}';
  }
  std::cout << ']';
}

void print_optional_edges(
    const std::optional<std::vector<CfgrConflictEdge>>& edges) {
  if (edges.has_value()) print_edges(*edges);
  else std::cout << "null";
}

void print_optional_indices(
    const std::optional<std::vector<std::size_t>>& values) {
  if (!values.has_value()) {
    std::cout << "null";
    return;
  }
  std::cout << '[';
  for (std::size_t index = 0; index < values->size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << (*values)[index];
  }
  std::cout << ']';
}

void print_objective(const std::optional<MappingSolverObjectiveValue>& value) {
  if (!value.has_value()) {
    std::cout << "\"objective_numerator\":null,\"objective_denominator\":null";
    return;
  }
  std::cout << "\"objective_numerator\":" << value->numerator
            << ",\"objective_denominator\":" << value->denominator
            << ",\"scenario_peak_cpu_ppm\":[";
  for (std::size_t index = 0; index < value->scenario_peak_cpu_ppm.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << value->scenario_peak_cpu_ppm[index];
  }
  std::cout << "],\"scenario_routed_traffic_bytes_per_second\":[";
  for (std::size_t index = 0;
       index < value->scenario_routed_traffic_bytes_per_second.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << value->scenario_routed_traffic_bytes_per_second[index];
  }
  std::cout << ']';
}

void print_index_array(const std::vector<std::size_t>& values) {
  std::cout << '[';
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index != 0) std::cout << ',';
    std::cout << values[index];
  }
  std::cout << ']';
}

void print_indices(const char* name, const std::vector<std::size_t>& values) {
  std::cout << ",\"" << name << "\":";
  print_index_array(values);
}

}

int print_cfgr_multi(const MappingSolverInput& input, const Options& options,
                     BridgeTiming& timing) {
  const auto wall_time_ns = begin_algorithm(
      timing, options.maximum_end_to_end_time_ms,
      options.maximum_wall_time_ms * 1'000'000);
  CfgrMultiSearchResult result;
  if (timing.budget_exhausted_before_algorithm) {
    result.status = CfgrSearchStatus::SearchLimitReached;
    result.wall_time_limit_reached = true;
  } else {
    CfgrMultiSearchLimits limits{
        options.maximum_cfgr_function_groups,
        options.maximum_cfgr_assignment_candidates,
        options.maximum_cfgr_route_candidate_evaluations,
        options.maximum_cfgr_group_size,
        wall_time_ns,
        {}};
    limits.conflict_guidance = options.cfgr_conflict_guidance;
    limits.incremental_objective_enabled = options.cfgr_incremental_objective_enabled;
    limits.input_validation_reuse_enabled = options.cfgr_input_validation_reuse_enabled;
    limits.candidate_cache_capacity = options.cfgr_candidate_cache_capacity;
    limits.adaptive_partial_validation_enabled = options.cfgr_adaptive_partial_validation_enabled;
    limits.dependency_partial_validation_enabled = options.cfgr_dependency_partial_validation_enabled;
    limits.ace_validation_enabled = options.cfgr_ace_enabled;
    limits.ace_adaptive_enabled = options.cfgr_ace_adaptive;
    limits.ace_fusion_enabled = !options.cfgr_ace_no_fusion;
    limits.ace_nonlink_cpu = options.cfgr_ace_cpu;
    limits.ace_nonlink_memory = options.cfgr_ace_memory;
    limits.ace_nonlink_affinity = options.cfgr_ace_affinity;
    limits.ace_nonlink_relations = options.cfgr_ace_relations;
    limits.ace_nonlink_deadline = options.cfgr_ace_deadline;
    result = cfgr_conflict_graph_guided_multi_from_input(input, limits);
    finish_algorithm(timing);
  }

  std::cout << "{\"schema_version\":1,\"record_type\":\"cfgr_multi\""
            << ",\"status\":\"" << status_name(result.status) << '\"'
            << ",\"candidate_scope\":\"bounded_from_input\""
            << ",\"global_claim\":false"
            << ",\"candidate_status\":";
  if (result.candidate.has_value()) {
    std::cout << '\"' << (result.candidate->status == SolverCandidateStatus::Feasible
                                ? "feasible"
                                : "infeasible")
              << '\"';
  } else {
    std::cout << "null";
  }
  std::cout << ",\"validation_status\":";
  if (result.candidate.has_value() && result.candidate->validation.has_value()) {
    std::cout << '\"'
              << (result.candidate->validation->feasible() ? "feasible"
                                                            : "infeasible")
              << '\"';
  } else {
    std::cout << "null";
  }
  std::cout << ",\"conflict_guidance\":\""
            << guidance_name(options.cfgr_conflict_guidance)
            << "\",\"incremental_objective_enabled\":"
            << (options.cfgr_incremental_objective_enabled ? "true" : "false")
            << ",\"input_validation_reuse_enabled\":"
            << (options.cfgr_input_validation_reuse_enabled ? "true" : "false")
            << ",\"solver_input_validation_calls\":" << result.solver_input_validation_calls
            << ",\"solver_input_validation_reuses\":" << result.solver_input_validation_reuses
            << ",\"candidate_cache_capacity\":" << options.cfgr_candidate_cache_capacity
            << ",\"candidate_cache_hits\":" << result.candidate_cache_hits
            << ",\"candidate_cache_misses\":" << result.candidate_cache_misses
            << ",\"candidate_cache_evictions\":" << result.candidate_cache_evictions
            << ",\"candidate_cache_peak_entries\":" << result.candidate_cache_peak_entries
            << ",\"candidate_mapping_validation_calls\":" << result.candidate_mapping_validation_calls
            << ",\"candidate_cache_lookups\":" << result.candidate_cache_lookups
            << ",\"candidate_cache_inserts\":" << result.candidate_cache_inserts
            << ",\"candidate_cache_peak_key_index_elements\":" << result.candidate_cache_peak_key_index_elements
            << ",\"candidate_cache_lookup_elapsed_ns\":" << result.candidate_cache_lookup_elapsed_ns
            << ",\"candidate_cache_insert_elapsed_ns\":" << result.candidate_cache_insert_elapsed_ns
            << ",\"candidate_cache_create_calls\":" << result.candidate_cache_create_calls
            << ",\"candidate_cache_create_elapsed_ns\":" << result.candidate_cache_create_elapsed_ns
            << ",\"candidate_cache_insert_only_elapsed_ns\":" << result.candidate_cache_insert_only_elapsed_ns
            << ",\"candidate_cache_eviction_elapsed_ns\":" << result.candidate_cache_eviction_elapsed_ns
            << ",\"candidate_cache_destroy_calls\":" << result.candidate_cache_destroy_calls
            << ",\"candidate_cache_destroy_elapsed_ns\":" << result.candidate_cache_destroy_elapsed_ns
            << ",\"candidate_cache_destroyed_entries\":" << result.candidate_cache_destroyed_entries
            << ",\"candidate_cache_peak_key_index_payload_bytes\":" << result.candidate_cache_peak_key_index_payload_bytes
            << ",\"adaptive_partial_validation_enabled\":"
            << (options.cfgr_adaptive_partial_validation_enabled ? "true" : "false")
            << ",\"partial_validation_calls\":" << result.partial_validation_calls
            << ",\"partial_validation_fallbacks\":" << result.partial_validation_fallbacks
            << ",\"partial_final_verification_calls\":" << result.partial_final_verification_calls
            << ",\"dependency_partial_validation_enabled\":"
            << (options.cfgr_dependency_partial_validation_enabled ? "true" : "false")
            << ",\"dependency_partial_validation_calls\":" << result.dependency_partial_validation_calls
            << ",\"dependency_partial_fallbacks\":" << result.dependency_partial_fallbacks
            << ",\"final_incumbent_validation_calls\":" << result.final_incumbent_validation_calls
            << ",\"final_incumbent_validation_passed\":"
            << (result.final_incumbent_validation_passed ? "true" : "false")
            << ",\"candidate_availability\":\"" << availability_name(result.candidate_availability) << '"'
            << ",\"final_validation_elapsed_ns\":" << result.final_validation_elapsed_ns
            << ",\"pre_search_elapsed_ns\":";
  if (timing.budget_exhausted_before_algorithm) std::cout << "null";
  else std::cout << result.pre_search_elapsed_ns;
  std::cout << ",\"total_elapsed_ns\":";
  if (timing.budget_exhausted_before_algorithm) std::cout << "null";
  else std::cout << result.total_elapsed_ns;
  std::cout << ",\"total_time_limit_reached\":";
  if (timing.budget_exhausted_before_algorithm) std::cout << "null";
  else std::cout << (result.total_time_limit_reached ? "true" : "false");
  std::cout << ",\"final_incumbent_validation_report\":";
  print_validation_report(result.final_incumbent_validation_report);
  std::cout
            << ",\"conflict_graph_edges\":" << result.conflict_graph.size()
            << ",\"structural_adjacency_edges\":"
            << result.structural_adjacency.size()
            << ",\"final_conflict_graph\":";
  print_edges(result.conflict_graph);
  std::cout << ",\"final_structural_adjacency\":";
  print_edges(result.structural_adjacency);
  std::cout << ",\"selected_function_group\":";
  print_index_array(result.selected_function_group);
  std::cout << ",\"winning_conflict_graph\":";
  print_optional_edges(result.winning_conflict_graph);
  std::cout << ",\"winning_structural_adjacency\":";
  print_optional_edges(result.winning_structural_adjacency);
  std::cout << ",\"winning_selected_function_group\":";
  print_optional_indices(result.winning_selected_function_group);
  std::cout
            << ",\"function_groups_examined\":"
            << result.function_groups_examined
            << ",\"assignment_candidates_examined\":"
            << result.assignment_candidates_examined
            << ",\"route_candidate_evaluations\":"
            << result.route_candidate_evaluations
            << ",\"initialization_assignment_candidates\":"
            << result.initialization_assignment_candidates
            << ",\"initialization_route_candidate_evaluations\":"
            << result.initialization_route_candidate_evaluations
            << ",\"initialization_elapsed_ns\":"
            << result.initialization_elapsed_ns
            << ",\"wall_elapsed_ns\":" << result.wall_elapsed_ns
            << ",\"wall_time_limit_reached\":"
            << (result.wall_time_limit_reached ? "true" : "false")
            << ",\"limits\":{\"maximum_function_groups\":"
            << options.maximum_cfgr_function_groups
            << ",\"maximum_assignment_candidates\":"
            << options.maximum_cfgr_assignment_candidates
            << ",\"maximum_route_candidate_evaluations\":"
            << options.maximum_cfgr_route_candidate_evaluations
            << ",\"maximum_group_size\":" << options.maximum_cfgr_group_size
            << ",\"maximum_wall_time_ms\":" << options.maximum_wall_time_ms
            << "},";
  print_objective(result.candidate.has_value()
                      ? std::optional<MappingSolverObjectiveValue>{
                            result.candidate->objective}
                      : std::nullopt);
  print_indices("assignment_node_indices", result.assignment_node_indices);
  print_indices("route_candidate_indices", result.route_candidate_indices);
  if (options.cfgr_ace_enabled) {
    std::cout << ",\"ace\":{\"adaptive\":" << (options.cfgr_ace_adaptive ? "true" : "false")
              << ",\"fusion\":" << (options.cfgr_ace_no_fusion ? "false" : "true")
              << ",\"initializations\":" << result.ace_initializations
              << ",\"unavailable_passes\":" << result.ace_unavailable_passes
              << ",\"incremental_calls\":" << result.ace_incremental_calls
              << ",\"full_fallback_calls\":" << result.ace_full_fallback_calls
              << ",\"selections\":" << result.ace_selections
              << ",\"rollbacks\":" << result.ace_rollbacks
              << ",\"objective_delta_calls\":" << result.ace_objective_delta_calls
              << ",\"objective_full_calls\":" << result.ace_objective_full_calls
              << ",\"objective_initializations\":" << result.ace_objective_initializations
              << ",\"objective_initialization_successes\":" << result.ace_objective_initialization_successes << '}';
    std::cout << ",\"ace_nonlink\":{\"cpu\":" << (options.cfgr_ace_cpu ? "true" : "false")
              << ",\"memory\":" << (options.cfgr_ace_memory ? "true" : "false")
              << ",\"affinity\":" << (options.cfgr_ace_affinity ? "true" : "false")
              << ",\"relations\":" << (options.cfgr_ace_relations ? "true" : "false")
              << ",\"deadline\":" << (options.cfgr_ace_deadline ? "true" : "false")
              << ",\"incremental_calls\":" << result.ace_nonlink_incremental_calls
              << ",\"fallback_calls\":" << result.ace_nonlink_fallback_calls
              << ",\"fallback_invalid_model\":" << result.ace_nonlink_fallback_invalid_model
              << ",\"fallback_route_bounds\":" << result.ace_nonlink_fallback_route_bounds
              << ",\"fallback_nonlink_bounds\":" << result.ace_nonlink_fallback_nonlink_bounds
              << ",\"fallback_candidate_shape\":" << result.ace_nonlink_fallback_candidate_shape
              << ",\"fallback_no_state\":" << result.ace_nonlink_fallback_no_state
              << ",\"fallback_policy\":" << result.ace_nonlink_fallback_policy
              << ",\"changed_functions\":" << result.ace_nonlink_changed_functions
              << ",\"cpu_functions\":" << result.ace_nonlink_cpu_functions
              << ",\"memory_functions\":" << result.ace_nonlink_memory_functions
              << ",\"affinity_functions\":" << result.ace_nonlink_affinity_functions
              << ",\"relation_groups\":" << result.ace_nonlink_relation_groups
              << ",\"deadline_functions\":" << result.ace_nonlink_deadline_functions << '}';
  }
  write_fixture_context(options, input, std::cout);
  write_source_provenance(std::cout);
  write_timing(timing, options.maximum_end_to_end_time_ms, std::cout);
  std::cout << "}\n";
  return result.status == CfgrSearchStatus::CandidateFound ? 0 : 1;
}

}
