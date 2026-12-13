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

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target cp02_workload workload_tests workload_contract_tests workload_runner clock_calibration realtime_baseline)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
