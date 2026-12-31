cmake_minimum_required(VERSION 3.16)
project(sdv_integration_runtime LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
add_subdirectory("../common-platform" common-platform-build)

set(RUNTIME_REPOSITORY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(RUNTIME_BUILD_PROVENANCE_HEADER
  "${CMAKE_CURRENT_BINARY_DIR}/generated/runtime_baseline_build_provenance.hpp"
)
file(GLOB_RECURSE RUNTIME_BUILD_PROVENANCE_INPUTS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/*.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/../common-platform/include/*.hpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/../common-platform/src/*.cpp"
)
execute_process(
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_REPOSITORY_ROOT=${RUNTIME_REPOSITORY_ROOT}
          -DRUNTIME_PROVENANCE_TEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/tools/runtime_baseline_build_provenance.hpp.in
          -DRUNTIME_PROVENANCE_OUTPUT=${RUNTIME_BUILD_PROVENANCE_HEADER}
          -DRUNTIME_CMAKE_GENERATOR=${CMAKE_GENERATOR}
          -DRUNTIME_BUILD_TYPE=${CMAKE_BUILD_TYPE}
          -DRUNTIME_COMPILER_ID=${CMAKE_CXX_COMPILER_ID}
          -DRUNTIME_COMPILER_VERSION=${CMAKE_CXX_COMPILER_VERSION}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_runtime_build_provenance.cmake"
  RESULT_VARIABLE RUNTIME_CONFIGURE_PROVENANCE_RESULT
)
if(NOT RUNTIME_CONFIGURE_PROVENANCE_RESULT EQUAL 0)
  message(FATAL_ERROR "Unable to capture runtime build provenance")
endif()
add_custom_command(
  OUTPUT "${RUNTIME_BUILD_PROVENANCE_HEADER}"
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_REPOSITORY_ROOT=${RUNTIME_REPOSITORY_ROOT}
          -DRUNTIME_PROVENANCE_TEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/tools/runtime_baseline_build_provenance.hpp.in
          -DRUNTIME_PROVENANCE_OUTPUT=${RUNTIME_BUILD_PROVENANCE_HEADER}
          -DRUNTIME_CMAKE_GENERATOR=${CMAKE_GENERATOR}
          -DRUNTIME_BUILD_TYPE=${CMAKE_BUILD_TYPE}
          -DRUNTIME_COMPILER_ID=${CMAKE_CXX_COMPILER_ID}
          -DRUNTIME_COMPILER_VERSION=${CMAKE_CXX_COMPILER_VERSION}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_runtime_build_provenance.cmake"
  DEPENDS
    ${RUNTIME_BUILD_PROVENANCE_INPUTS}
    "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/../common-platform/CMakeLists.txt"
    tools/generate_runtime_build_provenance.cmake
    tools/runtime_baseline_build_provenance.hpp.in
  VERBATIM
)

add_library(sdv_runtime
  src/runtime.cpp
  src/runtime_admission.cpp
  src/runtime_forecast_index.cpp
  src/runtime_freshness.cpp
  src/runtime_policy.cpp
  src/runtime_telemetry.cpp
  src/signal.cpp
  src/synthetic_work.cpp
)
target_include_directories(sdv_runtime PUBLIC
  include
  "${CMAKE_CURRENT_SOURCE_DIR}/../common-platform/include"
)
target_compile_features(sdv_runtime PUBLIC cxx_std_17)
target_link_libraries(sdv_runtime PUBLIC Threads::Threads cp02_workload)
option(SDV_PHASE_PROFILE "Enable research-only phase instrumentation" OFF)
if(SDV_PHASE_PROFILE)
  target_compile_definitions(sdv_runtime PRIVATE SDV_PHASE_PROFILE)
endif()

add_executable(runtime_scheduler_tests tests/runtime_scheduler_tests.cpp)
target_link_libraries(runtime_scheduler_tests PRIVATE sdv_runtime)
add_test(NAME runtime_scheduler_tests COMMAND runtime_scheduler_tests)

add_executable(pcas_differential_driver tests/pcas_differential_driver.cpp)
target_link_libraries(pcas_differential_driver PRIVATE sdv_runtime)

add_executable(diagnostic_phase_profile_tests tests/diagnostic_phase_profile_tests.cpp)
target_link_libraries(diagnostic_phase_profile_tests PRIVATE sdv_runtime)
add_test(NAME diagnostic_phase_profile_tests COMMAND diagnostic_phase_profile_tests)

add_executable(runtime_batch_tests tests/runtime_batch_tests.cpp)
target_link_libraries(runtime_batch_tests PRIVATE sdv_runtime)
add_test(NAME runtime_batch_tests COMMAND runtime_batch_tests)

add_executable(runtime_release_policy_tests tests/runtime_release_policy_tests.cpp)
target_link_libraries(runtime_release_policy_tests PRIVATE sdv_runtime)
add_test(NAME runtime_release_policy_tests COMMAND runtime_release_policy_tests)

add_executable(runtime_forecast_cache_tests tests/runtime_forecast_cache_tests.cpp)
target_link_libraries(runtime_forecast_cache_tests PRIVATE sdv_runtime)
add_test(NAME runtime_forecast_cache_tests COMMAND runtime_forecast_cache_tests)

add_executable(runtime_release_worker_tests tests/runtime_release_worker_tests.cpp)
target_link_libraries(runtime_release_worker_tests PRIVATE sdv_runtime)
add_test(NAME runtime_release_worker_tests COMMAND runtime_release_worker_tests)

add_executable(runtime_admission_reclaim_tests tests/runtime_admission_reclaim_tests.cpp)
target_link_libraries(runtime_admission_reclaim_tests PRIVATE sdv_runtime)
add_test(NAME runtime_admission_reclaim_tests COMMAND runtime_admission_reclaim_tests)

add_executable(runtime_clock_failure_tests tests/runtime_clock_failure_tests.cpp)
target_link_libraries(runtime_clock_failure_tests PRIVATE sdv_runtime)
add_test(NAME runtime_clock_failure_tests COMMAND runtime_clock_failure_tests)

add_executable(runtime_freshness_tests tests/runtime_freshness_tests.cpp)
target_link_libraries(runtime_freshness_tests PRIVATE sdv_runtime)
add_test(NAME runtime_freshness_tests COMMAND runtime_freshness_tests)

add_executable(runtime_lifecycle_tests tests/runtime_lifecycle_tests.cpp)
target_link_libraries(runtime_lifecycle_tests PRIVATE sdv_runtime)
add_test(NAME runtime_lifecycle_tests COMMAND runtime_lifecycle_tests)

add_executable(runtime_start_failure_tests tests/runtime_start_failure_tests.cpp)
target_link_libraries(runtime_start_failure_tests PRIVATE sdv_runtime)
add_test(NAME runtime_start_failure_tests COMMAND runtime_start_failure_tests)

add_executable(signal_tests tests/signal_tests.cpp)
target_link_libraries(signal_tests PRIVATE sdv_runtime)
add_test(NAME signal_tests COMMAND signal_tests)

add_library(runtime_baseline_provenance
  "${RUNTIME_BUILD_PROVENANCE_HEADER}"
  tools/runtime_baseline_manifest.cpp
  tools/runtime_baseline_provenance.cpp
  tools/runtime_baseline_platform.cpp
)
target_include_directories(runtime_baseline_provenance PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/tools"
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_link_libraries(runtime_baseline_provenance PUBLIC sdv_runtime)

add_executable(runtime_baseline
  tools/runtime_baseline.cpp
  tools/runtime_baseline_collection.cpp
  tools/runtime_baseline_options.cpp
  tools/runtime_release_plan.cpp
  tools/runtime_baseline_file.cpp
  tools/runtime_baseline_runner.cpp
  tools/runtime_baseline_samples.cpp
  tools/runtime_baseline_output.cpp
)
target_link_libraries(runtime_baseline PRIVATE runtime_baseline_provenance)
add_executable(runtime_baseline_finish_failure_test_driver
  tools/runtime_baseline.cpp
  tools/runtime_baseline_collection.cpp
  tools/runtime_baseline_options.cpp
  tools/runtime_release_plan.cpp
  tools/runtime_baseline_file.cpp
  tools/runtime_baseline_runner.cpp
  tools/runtime_baseline_samples.cpp
  tools/runtime_baseline_output.cpp
)
target_compile_definitions(runtime_baseline_finish_failure_test_driver
  PRIVATE SDV_TEST_ARTIFACT_FINISH_FAILURE)
target_link_libraries(runtime_baseline_finish_failure_test_driver
  PRIVATE runtime_baseline_provenance)
add_test(NAME runtime_baseline_pcas_work_finish_failure
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DFAILURE_DRIVER=$<TARGET_FILE:runtime_baseline_finish_failure_test_driver>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_pcas_work_finish_failure.cmake"
)
add_executable(runtime_baseline_descriptor_failure_test_driver
  tools/runtime_baseline.cpp
  tools/runtime_baseline_collection.cpp
  tools/runtime_baseline_options.cpp
  tools/runtime_release_plan.cpp
  tools/runtime_baseline_file.cpp
  tools/runtime_baseline_runner.cpp
  tools/runtime_baseline_samples.cpp
  tools/runtime_baseline_output.cpp
)
target_compile_definitions(runtime_baseline_descriptor_failure_test_driver
  PRIVATE SDV_TEST_DESCRIPTOR_FAILURE)
target_link_libraries(runtime_baseline_descriptor_failure_test_driver
  PRIVATE runtime_baseline_provenance)
add_test(NAME runtime_baseline_descriptor_allocation_failure
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline_descriptor_failure_test_driver>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_descriptor_failure.cmake"
)
add_test(NAME runtime_baseline_help COMMAND runtime_baseline --help)
set_tests_properties(runtime_baseline_help PROPERTIES
  PASS_REGULAR_EXPRESSION "Usage: runtime_baseline"
)
add_test(NAME runtime_baseline_invalid_args COMMAND runtime_baseline invalid)
set_tests_properties(runtime_baseline_invalid_args PROPERTIES WILL_FAIL TRUE)
add_test(NAME runtime_baseline_csv_smoke
  COMMAND runtime_baseline qa-run 1 2 10 1 2 fifo off 10000000 10000000
)
set_tests_properties(runtime_baseline_csv_smoke PROPERTIES
  PASS_REGULAR_EXPRESSION "offered_count=2"
)
add_test(NAME runtime_baseline_bundle_success
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_bundle_success.cmake"
)
add_test(NAME runtime_baseline_bundle_failure
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_bundle_failure.cmake"
)
add_test(NAME runtime_baseline_admission_mode
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_admission_mode.cmake"
)
add_test(NAME runtime_baseline_release_policy
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_release_policy.cmake"
)
add_test(NAME runtime_baseline_pcas
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_pcas.cmake"
)
add_test(NAME runtime_baseline_pcas_work_diagnostics
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_pcas_work.cmake"
)
add_test(NAME runtime_baseline_pcas_ablations
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_pcas_ablations.cmake"
)
add_test(NAME runtime_baseline_pcas_forecast_cache
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_pcas_forecast_cache.cmake"
)
add_test(NAME runtime_baseline_contention
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_contention.cmake"
)
add_test(NAME runtime_baseline_freshness
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_freshness.cmake"
)
add_test(NAME runtime_baseline_symlink_rejection
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_symlink_rejection.cmake"
)
add_executable(runtime_baseline_provenance_tests
  tests/runtime_baseline_provenance_tests.cpp
)
target_link_libraries(runtime_baseline_provenance_tests PRIVATE runtime_baseline_provenance)
add_test(NAME runtime_baseline_provenance_tests
  COMMAND runtime_baseline_provenance_tests
)
add_executable(runtime_baseline_collection_tests
  tests/runtime_baseline_collection_tests.cpp
  tools/runtime_baseline_collection.cpp
)

add_executable(runtime_baseline_sample_tests
  tests/runtime_baseline_sample_tests.cpp
  tools/runtime_baseline_samples.cpp
)
target_include_directories(runtime_baseline_sample_tests PRIVATE tools)
target_link_libraries(runtime_baseline_sample_tests PRIVATE sdv_runtime)
add_test(NAME runtime_baseline_sample_tests COMMAND runtime_baseline_sample_tests)
target_include_directories(runtime_baseline_collection_tests PRIVATE tools)
target_link_libraries(runtime_baseline_collection_tests PRIVATE sdv_runtime)
add_test(NAME runtime_baseline_collection_tests
  COMMAND runtime_baseline_collection_tests
)
add_executable(runtime_release_plan_tests
  tests/runtime_release_plan_tests.cpp
  tools/runtime_release_plan.cpp
)
target_include_directories(runtime_release_plan_tests PRIVATE tools)
target_link_libraries(runtime_release_plan_tests PRIVATE sdv_runtime)
add_test(NAME runtime_release_plan_tests COMMAND runtime_release_plan_tests)
add_test(NAME runtime_baseline_build_provenance
  COMMAND "${CMAKE_COMMAND}"
          -DSDV_SOURCE_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/..
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -DOUTER_GENERATOR=${CMAKE_GENERATOR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_baseline_build_provenance.cmake"
)
set_tests_properties(runtime_baseline_build_provenance PROPERTIES TIMEOUT 120)
add_executable(runtime_baseline_interruption_tests
  tests/runtime_baseline_interruption_tests.cpp
)
add_test(NAME runtime_baseline_interruption_tests
  COMMAND runtime_baseline_interruption_tests $<TARGET_FILE:runtime_baseline>
)
set_tests_properties(runtime_baseline_interruption_tests PROPERTIES TIMEOUT 10)
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
add_test(NAME runtime_contention_analysis_tests
  COMMAND "${Python3_EXECUTABLE}"
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_contention_analysis_test.py"
)
add_test(NAME runtime_contention_campaign_tests
  COMMAND "${Python3_EXECUTABLE}"
          "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_contention_campaign_test.py"
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target sdv_runtime runtime_scheduler_tests runtime_batch_tests runtime_release_policy_tests runtime_forecast_cache_tests runtime_release_worker_tests runtime_admission_reclaim_tests runtime_clock_failure_tests runtime_freshness_tests runtime_lifecycle_tests runtime_start_failure_tests signal_tests runtime_baseline_provenance runtime_baseline runtime_baseline_descriptor_failure_test_driver runtime_baseline_finish_failure_test_driver runtime_baseline_provenance_tests runtime_baseline_collection_tests runtime_baseline_sample_tests runtime_release_plan_tests runtime_baseline_interruption_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
