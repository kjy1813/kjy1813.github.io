cmake_minimum_required(VERSION 3.16)
project(cp02_workload LANGUAGES CXX)

include(CTest)

add_library(cp02_workload src/workload.cpp)
target_include_directories(cp02_workload PUBLIC include)
target_compile_features(cp02_workload PUBLIC cxx_std_17)

add_executable(workload_tests tests/workload_tests.cpp)
target_link_libraries(workload_tests PRIVATE cp02_workload)
add_test(NAME workload_tests COMMAND workload_tests)

add_executable(workload_contract_tests tests/workload_contract_tests.cpp)
target_link_libraries(workload_contract_tests PRIVATE cp02_workload)
add_test(NAME workload_contract_tests COMMAND workload_contract_tests)

add_executable(workload_runner tools/workload_runner.cpp)
target_link_libraries(workload_runner PRIVATE cp02_workload)
add_executable(clock_calibration tools/clock_calibration.cpp)
target_compile_features(clock_calibration PRIVATE cxx_std_17)
add_executable(realtime_baseline
  tools/realtime_baseline.cpp
  tools/realtime_baseline_cli.cpp
)
target_link_libraries(realtime_baseline PRIVATE cp02_workload)

add_library(ee_mapping_validator
  dev03-ace/constraint_ir.cpp
  dev03-ace/nonlink_compile.cpp
  dev03-ace/nonlink_issues.cpp
  dev03-ace/nonlink_state.cpp
  dev03-ace/route_ace.cpp
  dev03-ace/route_bridge.cpp
  src/mapping_baselines.cpp
  src/mapping_benchmark.cpp
  src/mapping_candidate.cpp
  src/mapping_evaluator.cpp
  src/mapping_exhaustive.cpp
  src/mapping_feasibility.cpp
  src/mapping_greedy.cpp
  src/mapping_model.cpp
  src/mapping_objective_fixture.cpp
  src/mapping_routing.cpp
  src/mapping_solver_bridge.cpp
  src/mapping_solver_adaptive_multi_start.cpp
  src/mapping_solver_balanced_multi_start.cpp
  src/mapping_solver_candidate.cpp
  src/mapping_solver_cfgr.cpp
  src/mapping_solver_cfgr_multi.cpp
  src/mapping_solver_constructive.cpp
  src/mapping_solver_exact_reassignment.cpp
  src/mapping_solver_input.cpp
  src/mapping_solver_index_objective.cpp
  src/mapping_solver_incremental_data.cpp
  src/mapping_solver_incremental_objective.cpp
  src/mapping_solver_json_model.cpp
  src/mapping_solver_local_search.cpp
  src/mapping_solver_multi_start.cpp
  src/mapping_solver_numeric.cpp
  src/mapping_solver_objective.cpp
  src/mapping_solver_oracle.cpp
  src/mapping_solver_profile.cpp
  src/mapping_solver_search_evaluation.cpp
  src/mapping_solver_start_initialization.cpp
  src/mapping_validator.cpp
)
target_include_directories(ee_mapping_validator PUBLIC include PRIVATE src)
target_compile_features(ee_mapping_validator PUBLIC cxx_std_17)

add_executable(mapping_validator_tests tests/mapping_validator_tests.cpp)
target_link_libraries(mapping_validator_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_validator_tests COMMAND mapping_validator_tests)

add_executable(mapping_evaluator_tests tests/mapping_evaluator_tests.cpp)
target_link_libraries(mapping_evaluator_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_evaluator_tests COMMAND mapping_evaluator_tests)

add_executable(mapping_baseline_tests tests/mapping_baseline_tests.cpp)
target_link_libraries(mapping_baseline_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_baseline_tests COMMAND mapping_baseline_tests)

add_executable(mapping_search_budget_tests tests/mapping_search_budget_tests.cpp)
target_link_libraries(mapping_search_budget_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_search_budget_tests COMMAND mapping_search_budget_tests)

add_executable(mapping_canonical_path_tests tests/mapping_canonical_path_tests.cpp)
target_include_directories(mapping_canonical_path_tests PRIVATE src)
target_link_libraries(mapping_canonical_path_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_canonical_path_tests COMMAND mapping_canonical_path_tests)

add_executable(mapping_path_comparison_tests
  tests/mapping_path_comparison_tests.cpp
)
add_library(mapping_path_comparison
  tools/mapping_path_comparison.cpp
  tools/mapping_path_fixture.cpp
)
target_include_directories(mapping_path_comparison PUBLIC tools PRIVATE src)
target_link_libraries(mapping_path_comparison PUBLIC ee_mapping_validator)
target_compile_features(mapping_path_comparison PUBLIC cxx_std_17)
target_link_libraries(mapping_path_comparison_tests PRIVATE
  mapping_path_comparison
)
add_test(NAME mapping_path_comparison_tests COMMAND mapping_path_comparison_tests)

add_executable(mapping_greedy_comparison_tests
  tests/mapping_greedy_comparison_tests.cpp
)
add_library(mapping_greedy_comparison
  tools/mapping_greedy_comparison.cpp
  tools/mapping_greedy_equivalence.cpp
  tools/mapping_greedy_fixture.cpp
)
target_include_directories(mapping_greedy_comparison PUBLIC tools PRIVATE src)
target_link_libraries(mapping_greedy_comparison PUBLIC
  mapping_path_comparison
)
target_compile_features(mapping_greedy_comparison PUBLIC cxx_std_17)
target_link_libraries(mapping_greedy_comparison_tests PRIVATE
  mapping_greedy_comparison
)
add_test(NAME mapping_greedy_comparison_tests
  COMMAND mapping_greedy_comparison_tests
)

add_executable(mapping_greedy_compare
  tools/mapping_greedy_compare_cli.cpp
)
target_link_libraries(mapping_greedy_compare PRIVATE
  mapping_greedy_comparison
)
add_test(NAME mapping_greedy_compare_cli_equivalence
  COMMAND mapping_greedy_compare --fixture dense --middle-nodes 4 --seed 19
)
set_tests_properties(mapping_greedy_compare_cli_equivalence PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"candidate_equivalent\":true.*\"assignments_equivalent\":true.*\"routes_equivalent\":true.*\"validation_equivalent\":true.*\"objective_equivalent\":true.*\"metrics_equivalent\":true.*\"comparison_complete\":true.*\"search_truncated\":false"
)
add_test(NAME mapping_greedy_compare_cli_guard
  COMMAND mapping_greedy_compare --fixture dense --middle-nodes 4
    --max-reference-paths 1
)
set_tests_properties(mapping_greedy_compare_cli_guard PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"reference_guard\":\{\"status\":\"PathLimitReached\".*\"original_reference\":\{\"method_status\":\"NotRun\".*\"candidate_equivalent\":null.*\"comparison_complete\":false.*\"search_truncated\":true"
)

add_executable(mapping_path_compare tools/mapping_path_compare_cli.cpp)
target_link_libraries(mapping_path_compare PRIVATE mapping_path_comparison)
add_test(NAME mapping_path_compare_cli_guard
  COMMAND mapping_path_compare --fixture dense --max-reference-paths 1
)
set_tests_properties(mapping_path_compare_cli_guard PROPERTIES
  PASS_REGULAR_EXPRESSION "\"search_truncated\":true"
)

add_executable(mapping_benchmark tools/mapping_benchmark.cpp)
target_link_libraries(mapping_benchmark PRIVATE ee_mapping_validator)

add_executable(mapping_benchmark_tests tests/mapping_benchmark_tests.cpp)
target_link_libraries(mapping_benchmark_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_benchmark_tests COMMAND mapping_benchmark_tests)

add_executable(mapping_objective_fixture_tests
  tests/mapping_objective_fixture_tests.cpp
)
target_link_libraries(mapping_objective_fixture_tests PRIVATE
  ee_mapping_validator
)
add_test(NAME mapping_objective_fixture_tests
  COMMAND mapping_objective_fixture_tests
)

add_executable(mapping_objective_fixture
  tools/mapping_objective_fixture.cpp
)
target_link_libraries(mapping_objective_fixture PRIVATE ee_mapping_validator)
add_test(NAME mapping_objective_fixture_nominal_cli
  COMMAND mapping_objective_fixture --objective nominal
)
set_tests_properties(mapping_objective_fixture_nominal_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"x_node\":\"ecu-2\".*\"nominal_peak_sum_ppm\":1850000"
)
add_test(NAME mapping_objective_fixture_robust_cli
  COMMAND mapping_objective_fixture --objective robust
)
set_tests_properties(mapping_objective_fixture_robust_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"x_node\":\"ecu-1\".*\"worst_scenario_peak_ppm\":700000"
)

add_executable(mapping_solver_tests tests/mapping_solver_tests.cpp)
target_include_directories(mapping_solver_tests PRIVATE tests)
target_link_libraries(mapping_solver_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_solver_tests COMMAND mapping_solver_tests)

add_executable(mapping_index_objective_tests
  tests/mapping_index_objective_tests.cpp
  tests/diagnostic/mapping_cycle_trap_fixture.cpp
)
target_include_directories(mapping_index_objective_tests PRIVATE
  src
  tests
  tests/diagnostic
)
target_link_libraries(mapping_index_objective_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_index_objective_tests COMMAND mapping_index_objective_tests)

add_executable(mapping_incremental_objective_tests
  tests/mapping_incremental_objective_tests.cpp
  tests/diagnostic/mapping_cycle_trap_fixture.cpp
)
target_include_directories(mapping_incremental_objective_tests PRIVATE src tests)
target_link_libraries(mapping_incremental_objective_tests PRIVATE
  ee_mapping_validator)
add_test(NAME mapping_incremental_objective_tests
  COMMAND mapping_incremental_objective_tests)

add_executable(mapping_local_search_tests
  tests/mapping_local_search_tests.cpp
)
target_include_directories(mapping_local_search_tests PRIVATE tests)
target_link_libraries(mapping_local_search_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_local_search_tests COMMAND mapping_local_search_tests)

add_executable(mapping_cfgr_tests tests/mapping_cfgr_tests.cpp)
target_link_libraries(mapping_cfgr_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_cfgr_tests COMMAND mapping_cfgr_tests)

add_executable(mapping_cfgr_multi_tests tests/mapping_cfgr_multi_tests.cpp)
target_link_libraries(mapping_cfgr_multi_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_cfgr_multi_tests COMMAND mapping_cfgr_multi_tests)
add_executable(cfgr_finite_correctness tests/cfgr_finite_correctness.cpp)
target_include_directories(cfgr_finite_correctness PRIVATE src)
target_link_libraries(cfgr_finite_correctness PRIVATE ee_mapping_validator)
add_test(NAME cfgr_finite_correctness COMMAND cfgr_finite_correctness)

add_executable(mapping_local_search_boundary_tests
  tests/mapping_local_search_boundary_tests.cpp
)
target_include_directories(mapping_local_search_boundary_tests PRIVATE tests)
target_link_libraries(mapping_local_search_boundary_tests PRIVATE
  ee_mapping_validator)
add_test(NAME mapping_local_search_boundary_tests
  COMMAND mapping_local_search_boundary_tests)

add_executable(mapping_cycle_trap_diagnostic_tests
  tests/diagnostic/mapping_cycle_trap_fixture.cpp
  tests/diagnostic/mapping_cycle_trap_tests.cpp
)
target_include_directories(mapping_cycle_trap_diagnostic_tests PRIVATE
  tests/diagnostic)
target_link_libraries(mapping_cycle_trap_diagnostic_tests PRIVATE
  ee_mapping_validator)
add_test(NAME mapping_cycle_trap_diagnostic_tests
  COMMAND mapping_cycle_trap_diagnostic_tests)

add_executable(mapping_four_function_move_tests
  tests/diagnostic/mapping_cycle_trap_fixture.cpp
  tests/diagnostic/mapping_four_function_move_tests.cpp
)
target_include_directories(mapping_four_function_move_tests PRIVATE
  src tests/diagnostic)
target_link_libraries(mapping_four_function_move_tests PRIVATE
  ee_mapping_validator)
add_test(NAME mapping_four_function_move_tests
  COMMAND mapping_four_function_move_tests)

add_executable(mapping_multi_start_tests
  tests/mapping_multi_start_tests.cpp
)
target_include_directories(mapping_multi_start_tests PRIVATE src tests)
target_link_libraries(mapping_multi_start_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_multi_start_tests COMMAND mapping_multi_start_tests)

add_executable(mapping_adaptive_multi_start_tests
  tests/mapping_adaptive_multi_start_tests.cpp
)
target_include_directories(mapping_adaptive_multi_start_tests PRIVATE tests)
target_link_libraries(mapping_adaptive_multi_start_tests PRIVATE
  ee_mapping_validator
)
add_test(NAME mapping_adaptive_multi_start_tests
  COMMAND mapping_adaptive_multi_start_tests
)

add_library(mapping_solver_fixture
  tools/mapping_diverse_fixture.cpp
  tools/mapping_size_fixture.cpp
  tools/mapping_solver_fixture.cpp
)
target_include_directories(mapping_solver_fixture PUBLIC tools)
target_link_libraries(mapping_solver_fixture PUBLIC ee_mapping_validator)
target_compile_features(mapping_solver_fixture PUBLIC cxx_std_17)

add_executable(dev03_cfgr_tests dev03-ace/cfgr_tests.cpp)
target_include_directories(dev03_cfgr_tests PRIVATE src tests)
target_link_libraries(dev03_cfgr_tests PRIVATE mapping_solver_fixture)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(dev03_cfgr_tests PRIVATE -Wall -Wextra -Werror -pedantic)
endif()
add_test(NAME dev03_cfgr_tests COMMAND dev03_cfgr_tests)

add_executable(cfgr_study_correctness tests/cfgr_study_correctness.cpp)
target_include_directories(cfgr_study_correctness PRIVATE src)
target_link_libraries(cfgr_study_correctness PRIVATE mapping_solver_fixture)
add_test(NAME cfgr_study_correctness COMMAND cfgr_study_correctness)

add_executable(mapping_solver_fixture_tests
  tests/mapping_solver_fixture_tests.cpp
)
target_link_libraries(mapping_solver_fixture_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_solver_fixture_tests
  COMMAND mapping_solver_fixture_tests
)

add_executable(mapping_diverse_fixture_tests
  tests/mapping_diverse_fixture_tests.cpp
)
target_link_libraries(mapping_diverse_fixture_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_diverse_fixture_tests
  COMMAND mapping_diverse_fixture_tests
)

add_executable(mapping_solver_bridge
  tools/mapping_solver_bridge.cpp
  tools/mapping_solver_bridge_cfgr_multi.cpp
  tools/mapping_solver_bridge_context.cpp
  tools/mapping_solver_bridge_generated.cpp
  tools/mapping_solver_bridge_greedy.cpp
  tools/mapping_solver_bridge_greedy_output.cpp
  tools/mapping_solver_bridge_local_search.cpp
  tools/mapping_solver_bridge_multi_start_options.cpp
  tools/mapping_solver_bridge_multi_start_output.cpp
  tools/mapping_solver_bridge_options.cpp
  tools/mapping_solver_bridge_timing.cpp
)
target_link_libraries(mapping_solver_bridge PRIVATE mapping_solver_fixture)
target_include_directories(mapping_solver_bridge PRIVATE src)
add_executable(mapping_solver_bridge_greedy_tests
  tests/mapping_solver_bridge_greedy_tests.cpp
  tools/mapping_solver_bridge_context.cpp
  tools/mapping_solver_bridge_generated.cpp
  tools/mapping_solver_bridge_greedy.cpp
  tools/mapping_solver_bridge_greedy_output.cpp
  tools/mapping_solver_bridge_multi_start_options.cpp
  tools/mapping_solver_bridge_options.cpp
  tools/mapping_solver_bridge_timing.cpp
)
target_include_directories(mapping_solver_bridge_greedy_tests PRIVATE tools)
target_link_libraries(mapping_solver_bridge_greedy_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_solver_bridge_greedy_tests
  COMMAND mapping_solver_bridge_greedy_tests
)
add_executable(mapping_solver_bridge_options_tests
  tests/mapping_solver_bridge_options_tests.cpp
  tools/mapping_solver_bridge_generated.cpp
  tools/mapping_solver_bridge_multi_start_options.cpp
  tools/mapping_solver_bridge_options.cpp
)
target_include_directories(mapping_solver_bridge_options_tests PRIVATE tools)
target_link_libraries(mapping_solver_bridge_options_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_solver_bridge_options_tests
  COMMAND mapping_solver_bridge_options_tests
)
add_executable(mapping_solver_bridge_timing_tests
  tests/mapping_solver_bridge_timing_tests.cpp
  tools/mapping_solver_bridge_timing.cpp
)
target_include_directories(mapping_solver_bridge_timing_tests PRIVATE tools)
add_test(NAME mapping_solver_bridge_timing_tests
  COMMAND mapping_solver_bridge_timing_tests
)
add_executable(mapping_diverse_cli_tests
  tests/mapping_diverse_cli_tests.cpp
  tools/mapping_solver_bridge_generated.cpp
  tools/mapping_solver_bridge_multi_start_options.cpp
  tools/mapping_solver_bridge_options.cpp
)
target_include_directories(mapping_diverse_cli_tests PRIVATE tools)
target_link_libraries(mapping_diverse_cli_tests PRIVATE mapping_solver_fixture)
add_test(NAME mapping_diverse_cli_tests COMMAND mapping_diverse_cli_tests)
add_test(NAME mapping_solver_bridge_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective robust --oracle
)
add_test(NAME mapping_solver_bridge_e2e_expired_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective robust --oracle
    --max-end-to-end-time-ms 0
)
set_tests_properties(mapping_solver_bridge_e2e_expired_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_greedy_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective robust
    --greedy --max-path-exploration-steps 1000
)
set_tests_properties(mapping_solver_bridge_greedy_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"projection_status":"exact".*"candidate_status":"feasible".*"validation_status":"feasible".*"objective_numerator":2112000000.*"assignment_node_indices":\[0,1,0,2\].*"route_candidate_indices":\[0\]]=]
)
add_test(NAME mapping_solver_bridge_greedy_limit_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --greedy --max-path-exploration-steps 0
)
set_tests_properties(mapping_solver_bridge_greedy_limit_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_diversified_greedy_cli
  COMMAND mapping_solver_bridge --fixture diversified --objective nominal
    --functions 4 --ecus 3 --options-per-function 2 --scenario-count 2
    --max-fan-out 1 --colocate-pairs 0 --separate-node-pairs 0
    --separate-domain-pairs 0 --node-cpu-capacity-microcores 1000000
    --node-memory-capacity-bytes 256
    --link-capacity-bytes-per-second 1000000 --partition train --seed 101
    --scenario-weight 1 --cpu-weight 10 --traffic-weight 1
    --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000
    --greedy --max-path-exploration-steps 10000
)
set_tests_properties(mapping_solver_bridge_diversified_greedy_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["candidate_status":"feasible".*"validation_status":"feasible".*"objective_numerator":498344000000.*"objective_denominator":2000000000000.*"assignment_node_indices":\[0,1,2,1\].*"route_candidate_indices":\[0,0,1\].*"name":"diversified-v1".*"route_generation":"direct-endpoint-candidates-v1"]=]
)
set_tests_properties(mapping_solver_bridge_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"optimal_within_candidates\".*\"objective_numerator\":2112000000"
)
add_test(NAME mapping_solver_bridge_sized_cli
  COMMAND mapping_solver_bridge --fixture sized --objective nominal
    --functions 4 --partition train --seed 101 --scenario-weight 1
    --cpu-weight 10 --traffic-weight 1 --cpu-scale-ppm 1000000
    --traffic-scale-bytes-per-second 1000000 --oracle
    --max-assignments 16 --max-routes 16
)
set_tests_properties(mapping_solver_bridge_sized_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"optimal_within_candidates\".*\"search_space_complete\":true.*\"limits\":\{\"maximum_assignments\":16,\"maximum_routes\":16\}.*\"name\":\"sized-v1\".*\"function_count\":4.*\"route_candidate_count\":12.*\"partition\":\"train\".*\"seed\":101"
)
add_test(NAME mapping_solver_bridge_sized_local_search_cli
  COMMAND mapping_solver_bridge --fixture sized --objective robust
    --functions 8 --partition train --seed 101 --scenario-weight 1
    --cpu-weight 10 --traffic-weight 1 --cpu-scale-ppm 1000000
    --traffic-scale-bytes-per-second 1000000 --local-search
    --max-candidate-evaluations 10000 --max-local-search-iterations 100
    --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_sized_local_search_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"candidate_found\".*\"locally_optimal\":true.*\"maximum_three_function_move_combinations\":0,\"maximum_four_function_move_combinations\":0,\"incremental_objective_enabled\":false.*\"function_count\":8.*\"partition\":\"train\".*\"seed\":101"
)
add_test(NAME mapping_solver_bridge_cfgr_multi_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --max-cfgr-function-groups 128
    --max-cfgr-assignment-candidates 256
    --max-cfgr-route-candidate-evaluations 256
    --max-cfgr-group-size 2 --cfgr-conflict-guidance structural
    --cfgr-no-incremental-objective --max-wall-time-ms 30000
)
add_test(NAME dev03_cfgr_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --max-cfgr-function-groups 128
    --max-cfgr-assignment-candidates 256
    --max-cfgr-route-candidate-evaluations 256 --max-cfgr-group-size 2
    --cfgr-ace --cfgr-ace-no-fusion
)
set_tests_properties(dev03_cfgr_cli PROPERTIES PASS_REGULAR_EXPRESSION
  [=["final_incumbent_validation_calls":1,"final_incumbent_validation_passed":true.*"ace":\{"adaptive":false,"fusion":false,"initializations":[1-9][0-9]*.*"incremental_calls":[1-9][0-9]*]=])
add_test(NAME dev03_nonlink_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --max-cfgr-function-groups 128
    --max-cfgr-assignment-candidates 256 --max-cfgr-route-candidate-evaluations 256
    --max-cfgr-group-size 2 --cfgr-ace --cfgr-ace-cpu --cfgr-ace-memory
    --cfgr-ace-affinity --cfgr-ace-relations --cfgr-ace-deadline
)
set_tests_properties(dev03_nonlink_cli PROPERTIES PASS_REGULAR_EXPRESSION
  [=["final_incumbent_validation_passed":true.*"ace_nonlink":\{"cpu":true,"memory":true,"affinity":true,"relations":true,"deadline":true,"incremental_calls":[1-9]]=])
add_test(NAME dev03_nonlink_relations_cli
  COMMAND mapping_solver_bridge --fixture constraints --objective nominal
    --cfgr-multi --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 2
    --cfgr-ace --cfgr-ace-cpu --cfgr-ace-memory --cfgr-ace-affinity
    --cfgr-ace-relations --cfgr-ace-deadline)
set_tests_properties(dev03_nonlink_relations_cli PROPERTIES PASS_REGULAR_EXPRESSION
  [=["final_incumbent_validation_passed":true.*"ace_nonlink":\{.*"incremental_calls":[1-9][0-9]*.*"relation_groups":[1-9][0-9]*]=])
add_test(NAME dev03_nonlink_requires_ace_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal --cfgr-multi --cfgr-ace-cpu)
set_tests_properties(dev03_nonlink_requires_ace_cli PROPERTIES WILL_FAIL TRUE)
set_tests_properties(mapping_solver_bridge_cfgr_multi_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["record_type":"cfgr_multi".*"status":"candidate_found".*"global_claim":false.*"conflict_guidance":"structural_only".*"incremental_objective_enabled":false.*"final_conflict_graph":\[.*"winning_conflict_graph":.*"winning_selected_function_group":.*"limits":\{"maximum_function_groups":128,"maximum_assignment_candidates":256,"maximum_route_candidate_evaluations":256,"maximum_group_size":2]=]
)
add_test(NAME mapping_solver_bridge_cfgr_multi_incremental_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --max-cfgr-function-groups 128
    --max-cfgr-assignment-candidates 256
    --max-cfgr-route-candidate-evaluations 256
    --max-cfgr-group-size 2 --cfgr-conflict-guidance validation-and-structural
    --cfgr-incremental-objective --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_cfgr_multi_incremental_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["record_type":"cfgr_multi".*"status":"candidate_found".*"conflict_guidance":"validation_and_structural".*"incremental_objective_enabled":true.*"objective_numerator":1862000000]=]
)
add_test(NAME mapping_solver_bridge_cfgr_multi_invalid_guidance_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --cfgr-conflict-guidance invalid
)
add_test(NAME mapping_solver_bridge_cfgr_input_reuse_cli
  COMMAND mapping_solver_bridge --fixture chained --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-reuse-input-validation
)
set_tests_properties(mapping_solver_bridge_cfgr_input_reuse_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"input_validation_reuse_enabled":true,"solver_input_validation_calls":5,"solver_input_validation_reuses":25.*"route_candidate_evaluations":25.*"objective_numerator":40000000]=]
)
add_test(NAME mapping_solver_bridge_cfgr_cache_cli
  COMMAND mapping_solver_bridge --fixture chained --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-candidate-cache-capacity 64
)
add_test(NAME mapping_solver_bridge_cfgr_cache_lifecycle_cli
  COMMAND mapping_solver_bridge --fixture chained --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-candidate-cache-capacity 1
)
set_tests_properties(mapping_solver_bridge_cfgr_cache_lifecycle_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"candidate_cache_hits":1,"candidate_cache_misses":24,"candidate_cache_evictions":23.*"candidate_cache_create_calls":1.*"candidate_cache_destroy_calls":1.*"candidate_cache_destroyed_entries":1,"candidate_cache_peak_key_index_payload_bytes":[0-9]+.*"candidate_availability":"verified_within_limit"]=]
)
set_tests_properties(mapping_solver_bridge_cfgr_cache_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["input_validation_reuse_enabled":false.*"candidate_cache_capacity":64,"candidate_cache_hits":11,"candidate_cache_misses":14,"candidate_cache_evictions":0,"candidate_cache_peak_entries":14,"candidate_mapping_validation_calls":14,"candidate_cache_lookups":25,"candidate_cache_inserts":14,"candidate_cache_peak_key_index_elements":56.*"route_candidate_evaluations":25]=]
)
add_test(NAME mapping_solver_bridge_cfgr_cache_combined_cli
  COMMAND mapping_solver_bridge --fixture chained --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-candidate-cache-capacity 64 --cfgr-reuse-input-validation
)
add_test(NAME mapping_solver_bridge_cfgr_partial_all_cli
  COMMAND mapping_solver_bridge --fixture constraints --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 2
    --cfgr-candidate-cache-capacity 64 --cfgr-reuse-input-validation
    --cfgr-adaptive-partial-validation
)
add_test(NAME mapping_solver_bridge_cfgr_dependency_all_cli
  COMMAND mapping_solver_bridge --fixture cpu-dependency --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-candidate-cache-capacity 64 --cfgr-reuse-input-validation
    --cfgr-adaptive-partial-validation --cfgr-dependency-partial-validation
)
set_tests_properties(mapping_solver_bridge_cfgr_dependency_all_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"candidate_cache_hits":14,"candidate_cache_misses":22.*"dependency_partial_validation_enabled":true,"dependency_partial_validation_calls":21,"dependency_partial_fallbacks":1,"final_incumbent_validation_calls":1,"final_incumbent_validation_passed":true,"candidate_availability":"verified_within_limit"]=]
)
add_test(NAME mapping_solver_bridge_cfgr_partial_only_cli
  COMMAND mapping_solver_bridge --fixture constraints --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 2
    --cfgr-no-incremental-objective --cfgr-adaptive-partial-validation
)
set_tests_properties(mapping_solver_bridge_cfgr_partial_only_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"incremental_objective_enabled":false,"input_validation_reuse_enabled":false.*"candidate_mapping_validation_calls":4.*"adaptive_partial_validation_enabled":true,"partial_validation_calls":14,"partial_validation_fallbacks":0,"partial_final_verification_calls":4]=]
)
set_tests_properties(mapping_solver_bridge_cfgr_partial_all_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"candidate_cache_hits":6,"candidate_cache_misses":8.*"candidate_mapping_validation_calls":2.*"adaptive_partial_validation_enabled":true,"partial_validation_calls":8,"partial_validation_fallbacks":0,"partial_final_verification_calls":2]=]
)
add_test(NAME mapping_solver_bridge_cfgr_partial_fallback_cli
  COMMAND mapping_solver_bridge --fixture chained --objective nominal --cfgr-multi
    --max-cfgr-function-groups 64 --max-cfgr-assignment-candidates 64
    --max-cfgr-route-candidate-evaluations 64 --max-cfgr-group-size 1
    --cfgr-adaptive-partial-validation
)
set_tests_properties(mapping_solver_bridge_cfgr_partial_fallback_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["status":"candidate_found".*"adaptive_partial_validation_enabled":true,"partial_validation_calls":0,"partial_validation_fallbacks":25,"partial_final_verification_calls":0]=]
)
set_tests_properties(mapping_solver_bridge_cfgr_cache_combined_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["input_validation_reuse_enabled":true,"solver_input_validation_calls":5,"solver_input_validation_reuses":14,"candidate_cache_capacity":64,"candidate_cache_hits":11,"candidate_cache_misses":14]=]
)
set_tests_properties(mapping_solver_bridge_cfgr_multi_invalid_guidance_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_cfgr_multi_incremental_conflict_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --cfgr-multi --cfgr-incremental-objective --cfgr-no-incremental-objective
)
set_tests_properties(mapping_solver_bridge_cfgr_multi_incremental_conflict_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_cfgr_multi_typed_telemetry_cli
  COMMAND mapping_solver_bridge --fixture infeasible --objective nominal
    --cfgr-multi --max-cfgr-function-groups 128
    --max-cfgr-assignment-candidates 256
    --max-cfgr-route-candidate-evaluations 256 --max-cfgr-group-size 2
    --cfgr-conflict-guidance validation-and-structural
)
set_tests_properties(mapping_solver_bridge_cfgr_multi_typed_telemetry_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_cfgr_multi_holdout_cli
  COMMAND mapping_solver_bridge --fixture sized --objective nominal
    --functions 4 --partition holdout --seed 101 --scenario-weight 1
    --cpu-weight 10 --traffic-weight 1 --cpu-scale-ppm 1000000
    --traffic-scale-bytes-per-second 1000000 --cfgr-multi
)
set_tests_properties(mapping_solver_bridge_cfgr_multi_holdout_cli PROPERTIES
  WILL_FAIL TRUE
)
add_test(NAME mapping_solver_bridge_multi_start_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --local-search --deterministic-multi-start
    --max-candidate-evaluations 1000 --max-local-search-iterations 100
    --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_multi_start_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"candidate_found\".*\"search_policy\":\"deterministic_two_start\".*\"starts_attempted\":2.*\"starts_completed\":2"
)
add_test(NAME mapping_solver_bridge_balanced_multi_start_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --local-search --balanced-deterministic-multi-start
    --incremental-objective --max-three-function-move-combinations 8
    --max-candidate-evaluations 1000 --max-local-search-iterations 100
    --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_balanced_multi_start_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"search_policy\":\"deterministic_two_start_balanced\".*\"starts\":\\[\\{\"start_index\":0,\"candidate_evaluation_quota\":500.*\\{\"start_index\":1,\"candidate_evaluation_quota\":500.*\"maximum_three_function_move_combinations\":8,\"maximum_four_function_move_combinations\":0,\"incremental_objective_enabled\":true"
)
add_test(NAME mapping_solver_bridge_adaptive_multi_start_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --local-search --adaptive-balanced-deterministic-multi-start
    --max-candidate-evaluations 20 --max-local-search-iterations 6
    --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_adaptive_multi_start_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"search_policy\":\"deterministic_two_start_adaptive_balanced\".*\"winning_start_index\":0.*\"redistributed_candidate_evaluation_quota\":7.*\"reinitializations\":1.*\"initial_objective_numerator\":"
)
add_test(NAME mapping_solver_bridge_profile_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective nominal
    --local-search --adaptive-balanced-deterministic-multi-start
    --profile-local-search --max-candidate-evaluations 20
    --max-local-search-iterations 6 --max-wall-time-ms 30000
)
set_tests_properties(mapping_solver_bridge_profile_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    [=["profile":\{"timing_clock":"steady_clock","timing_perturbs_profiled_run":true,"phase_timing_scope":"inclusive_nested","wall_limit_may_change_profiled_termination":true.*"initialization_elapsed_ns":[0-9]+.*"improvement_elapsed_ns":[0-9]+.*"move_elapsed_ns":[0-9]+.*"swap_elapsed_ns":[0-9]+.*"three_function_move_elapsed_ns":[0-9]+.*"four_function_move_elapsed_ns":[0-9]+.*"first_quota_elapsed_ns":[0-9]+.*"redistribution_elapsed_ns":[0-9]+.*"starts":\[\{"start_index":0.*\{"start_index":1]=]
)
add_test(NAME mapping_solver_bridge_diversified_oracle_cli
  COMMAND mapping_solver_bridge --fixture diversified --objective nominal
    --functions 4 --ecus 3 --options-per-function 2 --scenario-count 2
    --max-fan-out 1 --colocate-pairs 0 --separate-node-pairs 0
    --separate-domain-pairs 0 --node-cpu-capacity-microcores 1000000
    --node-memory-capacity-bytes 256
    --link-capacity-bytes-per-second 1000000 --partition train --seed 101
    --scenario-weight 1 --cpu-weight 10 --traffic-weight 1
    --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000
    --oracle --max-assignments 16 --max-routes 16
)
set_tests_properties(mapping_solver_bridge_diversified_oracle_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"optimal_within_candidates\".*\"search_space_complete\":true.*\"name\":\"diversified-v1\".*\"options_per_function\":2.*\"maximum_fan_out\":1.*\"partition\":\"train\".*\"seed\":101"
)
add_test(NAME mapping_solver_bridge_diversified_multi_start_cli
  COMMAND mapping_solver_bridge --fixture diversified --objective nominal
    --functions 4 --ecus 3 --options-per-function 2 --scenario-count 2
    --max-fan-out 1 --colocate-pairs 0 --separate-node-pairs 0
    --separate-domain-pairs 0 --node-cpu-capacity-microcores 1000000
    --node-memory-capacity-bytes 256
    --link-capacity-bytes-per-second 1000000 --partition train --seed 101
    --scenario-weight 1 --cpu-weight 10 --traffic-weight 1
    --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000
    --local-search --deterministic-multi-start
    --max-candidate-evaluations 1000 --max-local-search-iterations 100
    --max-wall-time-ms 1000
)
set_tests_properties(mapping_solver_bridge_diversified_multi_start_cli PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"status\":\"candidate_found\".*\"search_policy\":\"deterministic_two_start\".*\"maximum_wall_time_ms\":1000.*\"name\":\"diversified-v1\""
)
add_test(NAME mapping_solver_bridge_diversified_single_scenario_cli
  COMMAND mapping_solver_bridge --fixture diversified --objective nominal
    --functions 4 --ecus 3 --options-per-function 2 --scenario-count 1
    --max-fan-out 1 --colocate-pairs 0 --separate-node-pairs 0
    --separate-domain-pairs 0 --node-cpu-capacity-microcores 1000000
    --node-memory-capacity-bytes 256
    --link-capacity-bytes-per-second 1000000 --partition train --seed 9101
    --scenario-weight 1 --cpu-weight 10 --traffic-weight 1
    --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000
    --emit-model
)
set_tests_properties(mapping_solver_bridge_diversified_single_scenario_cli
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"scenario_generation\":\"single-scenario-v1\".*\"comparison_eligibility\":\"excluded-single-scenario-v1\""
)
add_test(NAME mapping_solver_bridge_diversified_single_option_cli
  COMMAND mapping_solver_bridge --fixture diversified --objective nominal
    --functions 4 --ecus 3 --options-per-function 1 --scenario-count 2
    --max-fan-out 1 --colocate-pairs 0 --separate-node-pairs 1
    --separate-domain-pairs 0 --node-cpu-capacity-microcores 1000000
    --node-memory-capacity-bytes 256
    --link-capacity-bytes-per-second 1000000 --partition train --seed 9103
    --scenario-weight 1 --cpu-weight 10 --traffic-weight 1
    --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000
    --emit-model
)
set_tests_properties(mapping_solver_bridge_diversified_single_option_cli
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"placement_choice\":\"fixed-single-option-v1\".*\"comparison_eligibility\":\"excluded-fixed-placement-v1\""
)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME mapping_solver_bridge_cfgr_control_id_json
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_cfgr_json.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_objective_milp_status_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_objective_milp.py"
  )
  add_test(NAME mapping_milp_status_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_milp.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_e2e_budget_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_e2e_budget.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_e2e_budget_milp_validation
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_e2e_budget.py"
      "$<TARGET_FILE:mapping_solver_bridge>" --real-milp-validation
  )
  set_tests_properties(mapping_e2e_budget_milp_validation PROPERTIES
    SKIP_RETURN_CODE 77)
  add_test(NAME mapping_holdout_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_holdout.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_local_search_freeze_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_local_search_freeze.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_frozen_candidate_safety_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_frozen_candidate_safety.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_adaptive_freeze_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_adaptive_freeze.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_policy_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_policies.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_four_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_four.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_hardening_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_hardening.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_supervisor_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_supervisor.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_boundary_contracts
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_boundaries.py"
  )
  add_test(NAME mapping_comparator_receipt_contracts
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_receipt.py"
  )
  add_test(NAME mapping_comparator_receipt_review_contracts
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_receipt_review.py"
  )
  add_test(NAME mapping_comparator_final_reliability
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_final_reliability.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_contract_privacy
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_contract_privacy.py"
  )
  add_test(NAME mapping_comparator_study_admission
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_study_admission.py"
  )
  add_test(NAME mapping_comparator_private_evidence_review
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_private_evidence_review.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_oracle_rereview
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_oracle_rereview.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_holdout_private_evidence
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_holdout_private_evidence.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_comparator_rejection_cleanup
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_rejection_cleanup.py"
  )
  add_test(NAME mapping_comparator_publication_safety
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_publication_safety.py"
  )
  add_test(NAME mapping_comparator_independent_publish
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_independent_publish.py"
  )
  add_test(NAME mapping_comparator_outer_harness_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator_outer_harness.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_diverse_multi_start_replay
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_diverse_replay.py"
      "$<TARGET_FILE:mapping_solver_bridge>" multi-start
  )
endif()

option(ZONALSDV_ENABLE_SCIPY_MILP_TESTS
  "Run optional SciPy MILP objective-fixture comparisons" OFF
)
if(Python3_Interpreter_FOUND AND ZONALSDV_ENABLE_SCIPY_MILP_TESTS)
  foreach(objective nominal robust)
    add_test(NAME mapping_objective_milp_${objective}
      COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/mapping_objective_milp.py"
        --objective "${objective}"
        --cpp-validator "$<TARGET_FILE:mapping_objective_fixture>"
    )
    set_tests_properties(mapping_objective_milp_${objective} PROPERTIES
      PASS_REGULAR_EXPRESSION "\"comparison_match\":true"
      SKIP_RETURN_CODE 77
    )
  endforeach()
  add_test(NAME mapping_milp_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_milp_integration.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_milp_provenance_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_milp_provenance.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  set_tests_properties(mapping_milp_provenance_integration PROPERTIES
    SKIP_RETURN_CODE 77)
  add_test(NAME mapping_comparator_scipy_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_comparator.py"
      "$<TARGET_FILE:mapping_solver_bridge>" --scipy
  )
  add_test(NAME mapping_diverse_integration
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_diverse_integration.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
  add_test(NAME mapping_diverse_full_replay_matrix
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_diverse_replay.py"
      "$<TARGET_FILE:mapping_solver_bridge>" all
  )
  set_tests_properties(mapping_diverse_full_replay_matrix PROPERTIES
    SKIP_RETURN_CODE 77)
endif()
add_test(NAME mapping_benchmark_cli COMMAND mapping_benchmark)
set_tests_properties(mapping_benchmark_cli PROPERTIES
  PASS_REGULAR_EXPRESSION "\\\"record_type\\\":\\\"metadata\\\""
)

find_package(Git QUIET)
if(Git_FOUND)
  add_test(NAME mapping_benchmark_provenance
    COMMAND "${CMAKE_COMMAND}"
      "-DTEST_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
      "-DTEST_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      "-DTEST_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
      "-DTEST_GIT_EXECUTABLE=${GIT_EXECUTABLE}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mapping_benchmark_provenance_test.cmake"
  )
  set_tests_properties(mapping_benchmark_provenance PROPERTIES TIMEOUT 180)
  add_test(NAME mapping_fixture_isolation
    COMMAND "${CMAKE_COMMAND}"
      "-DTEST_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
      "-DTEST_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      "-DTEST_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
      "-DTEST_GIT_EXECUTABLE=${GIT_EXECUTABLE}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mapping_fixture_isolation_test.cmake"
  )
  set_tests_properties(mapping_fixture_isolation PROPERTIES TIMEOUT 600)
  add_test(NAME mapping_fixture_path_safety
    COMMAND "${CMAKE_COMMAND}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mapping_fixture_path_safety_test.cmake"
  )
endif()

if(NOT Git_FOUND)
  set(GIT_EXECUTABLE "")
endif()

set(ZONALSDV_SOURCE_REVISION_HEADER
    "${CMAKE_CURRENT_BINARY_DIR}/generated/mapping_benchmark_source_revision.hpp")
add_custom_target(mapping_benchmark_source_revision
  COMMAND "${CMAKE_COMMAND}"
    "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DOUTPUT_FILE=${ZONALSDV_SOURCE_REVISION_HEADER}"
    "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateSourceRevision.cmake"
  BYPRODUCTS "${ZONALSDV_SOURCE_REVISION_HEADER}"
  VERBATIM
)
set_source_files_properties("${ZONALSDV_SOURCE_REVISION_HEADER}"
                            PROPERTIES GENERATED TRUE)
add_dependencies(mapping_benchmark mapping_benchmark_source_revision)
target_sources(mapping_benchmark PRIVATE "${ZONALSDV_SOURCE_REVISION_HEADER}")
target_include_directories(mapping_benchmark PRIVATE
                           "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(mapping_benchmark PRIVATE
  ZONALSDV_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
)
add_dependencies(mapping_path_compare mapping_benchmark_source_revision)
target_sources(mapping_path_compare PRIVATE
  "${ZONALSDV_SOURCE_REVISION_HEADER}"
)
target_include_directories(mapping_path_compare PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
add_dependencies(mapping_greedy_compare mapping_benchmark_source_revision)
target_sources(mapping_greedy_compare PRIVATE
  "${ZONALSDV_SOURCE_REVISION_HEADER}"
)
target_include_directories(mapping_greedy_compare PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
foreach(target mapping_solver_bridge mapping_solver_bridge_greedy_tests)
  add_dependencies(${target} mapping_benchmark_source_revision)
  target_sources(${target} PRIVATE "${ZONALSDV_SOURCE_REVISION_HEADER}")
  target_include_directories(${target} PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
  )
endforeach()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
foreach(target cp02_workload workload_tests workload_contract_tests workload_runner clock_calibration realtime_baseline ee_mapping_validator mapping_validator_tests mapping_evaluator_tests mapping_baseline_tests mapping_search_budget_tests mapping_canonical_path_tests mapping_path_comparison mapping_path_comparison_tests mapping_path_compare mapping_greedy_comparison mapping_greedy_comparison_tests mapping_greedy_compare mapping_benchmark mapping_benchmark_tests mapping_objective_fixture_tests mapping_objective_fixture mapping_solver_tests mapping_index_objective_tests mapping_incremental_objective_tests mapping_local_search_tests mapping_local_search_boundary_tests mapping_cycle_trap_diagnostic_tests mapping_four_function_move_tests mapping_multi_start_tests mapping_adaptive_multi_start_tests mapping_solver_fixture mapping_solver_fixture_tests mapping_diverse_fixture_tests mapping_solver_bridge mapping_solver_bridge_greedy_tests mapping_solver_bridge_options_tests mapping_solver_bridge_timing_tests mapping_diverse_cli_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
