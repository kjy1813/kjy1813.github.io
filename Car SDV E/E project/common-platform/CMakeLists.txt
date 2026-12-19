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
  src/mapping_solver_candidate.cpp
  src/mapping_solver_constructive.cpp
  src/mapping_solver_input.cpp
  src/mapping_solver_json_model.cpp
  src/mapping_solver_local_search.cpp
  src/mapping_solver_numeric.cpp
  src/mapping_solver_objective.cpp
  src/mapping_solver_oracle.cpp
  src/mapping_solver_search_evaluation.cpp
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

add_executable(mapping_local_search_tests
  tests/mapping_local_search_tests.cpp
)
target_include_directories(mapping_local_search_tests PRIVATE tests)
target_link_libraries(mapping_local_search_tests PRIVATE ee_mapping_validator)
add_test(NAME mapping_local_search_tests COMMAND mapping_local_search_tests)

add_library(mapping_solver_fixture
  tools/mapping_size_fixture.cpp
  tools/mapping_solver_fixture.cpp
)
target_include_directories(mapping_solver_fixture PUBLIC tools)
target_link_libraries(mapping_solver_fixture PUBLIC ee_mapping_validator)
target_compile_features(mapping_solver_fixture PUBLIC cxx_std_17)

add_executable(mapping_solver_fixture_tests
  tests/mapping_solver_fixture_tests.cpp
)
target_link_libraries(mapping_solver_fixture_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_solver_fixture_tests
  COMMAND mapping_solver_fixture_tests
)

add_executable(mapping_solver_bridge
  tools/mapping_solver_bridge.cpp
  tools/mapping_solver_bridge_options.cpp
)
target_link_libraries(mapping_solver_bridge PRIVATE mapping_solver_fixture)
add_executable(mapping_solver_bridge_options_tests
  tests/mapping_solver_bridge_options_tests.cpp
  tools/mapping_solver_bridge_options.cpp
)
target_include_directories(mapping_solver_bridge_options_tests PRIVATE tools)
target_link_libraries(mapping_solver_bridge_options_tests PRIVATE
  mapping_solver_fixture
)
add_test(NAME mapping_solver_bridge_options_tests
  COMMAND mapping_solver_bridge_options_tests
)
add_test(NAME mapping_solver_bridge_cli
  COMMAND mapping_solver_bridge --fixture tradeoff --objective robust --oracle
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
    "\"status\":\"candidate_found\".*\"locally_optimal\":true.*\"function_count\":8.*\"partition\":\"train\".*\"seed\":101"
)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME mapping_objective_milp_status_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_objective_milp.py"
  )
  add_test(NAME mapping_milp_status_tests
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mapping_milp.py"
      "$<TARGET_FILE:mapping_solver_bridge>"
  )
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

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target cp02_workload workload_tests workload_contract_tests workload_runner clock_calibration realtime_baseline ee_mapping_validator mapping_validator_tests mapping_evaluator_tests mapping_baseline_tests mapping_search_budget_tests mapping_canonical_path_tests mapping_path_comparison mapping_path_comparison_tests mapping_path_compare mapping_greedy_comparison mapping_greedy_comparison_tests mapping_greedy_compare mapping_benchmark mapping_benchmark_tests mapping_objective_fixture_tests mapping_objective_fixture mapping_solver_tests mapping_local_search_tests mapping_solver_fixture mapping_solver_fixture_tests mapping_solver_bridge mapping_solver_bridge_options_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
