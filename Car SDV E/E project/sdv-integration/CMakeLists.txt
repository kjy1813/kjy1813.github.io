cmake_minimum_required(VERSION 3.16)
project(sdv_integration_runtime LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
add_subdirectory("../common-platform" common-platform-build)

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

add_executable(runtime_baseline
  tools/runtime_baseline.cpp
  tools/runtime_baseline_runner.cpp
  tools/runtime_baseline_output.cpp
)
target_link_libraries(runtime_baseline PRIVATE sdv_runtime)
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

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target sdv_runtime runtime_scheduler_tests runtime_lifecycle_tests runtime_start_failure_tests signal_tests runtime_baseline)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
