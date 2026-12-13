cmake_minimum_required(VERSION 3.16)
project(sdv_integration_runtime LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)
add_subdirectory("../common-platform" common-platform-build)

add_library(sdv_runtime
  src/runtime.cpp
  src/signal.cpp
)
target_include_directories(sdv_runtime PUBLIC
  include
  "${CMAKE_CURRENT_SOURCE_DIR}/../common-platform/include"
)
target_compile_features(sdv_runtime PUBLIC cxx_std_17)
target_link_libraries(sdv_runtime PUBLIC Threads::Threads cp02_workload)

add_executable(runtime_tests tests/runtime_tests.cpp)
target_link_libraries(runtime_tests PRIVATE sdv_runtime)
add_test(NAME runtime_tests COMMAND runtime_tests)

add_executable(signal_tests tests/signal_tests.cpp)
target_link_libraries(signal_tests PRIVATE sdv_runtime)
add_test(NAME signal_tests COMMAND signal_tests)

add_executable(runtime_baseline tools/runtime_baseline.cpp)
target_link_libraries(runtime_baseline PRIVATE sdv_runtime)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(target sdv_runtime runtime_tests signal_tests runtime_baseline)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
