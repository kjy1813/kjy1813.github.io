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
  src/mapping_routing.cpp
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

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target cp02_workload workload_tests workload_contract_tests workload_runner clock_calibration realtime_baseline ee_mapping_validator mapping_validator_tests mapping_evaluator_tests mapping_baseline_tests mapping_search_budget_tests mapping_canonical_path_tests mapping_path_comparison mapping_path_comparison_tests mapping_path_compare mapping_benchmark mapping_benchmark_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
