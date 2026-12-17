cmake_minimum_required(VERSION 3.16)
project(sdv_integration_runtime LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
add_subdirectory("../common-platform" common-platform-build)

function(escape_cpp_string input output)
  set(value "${input}")
  string(REPLACE "\\" "\\\\" value "${value}")
  string(REPLACE "\"" "\\\"" value "${value}")
  string(REPLACE "\n" "\\n" value "${value}")
  set(${output} "${value}" PARENT_SCOPE)
endfunction()

set(RUNTIME_REPOSITORY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env GIT_MASTER=1 git -C "${RUNTIME_REPOSITORY_ROOT}" rev-parse HEAD
  RESULT_VARIABLE RUNTIME_SOURCE_COMMIT_RESULT
  OUTPUT_VARIABLE RUNTIME_SOURCE_COMMIT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env GIT_MASTER=1 git -C "${RUNTIME_REPOSITORY_ROOT}" status --porcelain
  RESULT_VARIABLE RUNTIME_SOURCE_DIRTY_RESULT
  OUTPUT_VARIABLE RUNTIME_SOURCE_STATUS
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
if(NOT RUNTIME_SOURCE_COMMIT_RESULT EQUAL 0)
  set(RUNTIME_SOURCE_COMMIT "UNKNOWN")
endif()
if(NOT RUNTIME_SOURCE_DIRTY_RESULT EQUAL 0)
  set(RUNTIME_SOURCE_DIRTY_JSON "null")
elseif(RUNTIME_SOURCE_STATUS STREQUAL "")
  set(RUNTIME_SOURCE_DIRTY_JSON "false")
else()
  set(RUNTIME_SOURCE_DIRTY_JSON "true")
endif()
string(TIMESTAMP RUNTIME_SOURCE_CAPTURE_TIME "%Y-%m-%dT%H:%M:%SZ" UTC)
escape_cpp_string("${RUNTIME_SOURCE_COMMIT}" RUNTIME_SOURCE_COMMIT_ESCAPED)
escape_cpp_string("${RUNTIME_SOURCE_CAPTURE_TIME}" RUNTIME_SOURCE_CAPTURE_TIME_ESCAPED)
escape_cpp_string("${CMAKE_GENERATOR}" RUNTIME_CMAKE_GENERATOR_ESCAPED)
escape_cpp_string("${CMAKE_BUILD_TYPE}" RUNTIME_BUILD_TYPE_ESCAPED)
escape_cpp_string("${CMAKE_CXX_COMPILER_ID}" RUNTIME_COMPILER_ID_ESCAPED)
escape_cpp_string("${CMAKE_CXX_COMPILER_VERSION}" RUNTIME_COMPILER_VERSION_ESCAPED)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
  tools/runtime_baseline_build_provenance.hpp.in
  "${CMAKE_CURRENT_BINARY_DIR}/generated/runtime_baseline_build_provenance.hpp"
  @ONLY
)

add_library(sdv_runtime
  src/runtime.cpp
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

add_executable(runtime_scheduler_tests tests/runtime_scheduler_tests.cpp)
target_link_libraries(runtime_scheduler_tests PRIVATE sdv_runtime)
add_test(NAME runtime_scheduler_tests COMMAND runtime_scheduler_tests)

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
  tools/runtime_baseline_file.cpp
  tools/runtime_baseline_runner.cpp
  tools/runtime_baseline_output.cpp
)
target_link_libraries(runtime_baseline PRIVATE runtime_baseline_provenance)
add_test(NAME runtime_baseline_help COMMAND runtime_baseline --help)
set_tests_properties(runtime_baseline_help PROPERTIES
  PASS_REGULAR_EXPRESSION "Usage: runtime_baseline"
)
add_test(NAME runtime_baseline_invalid_args COMMAND runtime_baseline invalid)
set_tests_properties(runtime_baseline_invalid_args PROPERTIES WILL_FAIL TRUE)
add_test(NAME runtime_baseline_csv_smoke
  COMMAND runtime_baseline qa-run 1 2 10 1 2 fifo off 10000000 10000000
          --csv-output "${CMAKE_CURRENT_BINARY_DIR}/runtime_baseline-smoke.csv"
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
add_executable(runtime_baseline_interruption_tests
  tests/runtime_baseline_interruption_tests.cpp
)
add_test(NAME runtime_baseline_interruption_tests
  COMMAND runtime_baseline_interruption_tests $<TARGET_FILE:runtime_baseline>
)
set_tests_properties(runtime_baseline_interruption_tests PROPERTIES TIMEOUT 10)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target sdv_runtime runtime_scheduler_tests runtime_lifecycle_tests runtime_start_failure_tests signal_tests runtime_baseline_provenance runtime_baseline runtime_baseline_provenance_tests runtime_baseline_interruption_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
