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
  src/timestamp_capability.cpp
  src/mts_eq_boundary.cpp
  src/mts_eq_live_temporal.cpp
  src/mts_eq_temporal.cpp
  src/mts_eq_recovery.cpp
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
add_executable(runtime_worker_allocation_tests tests/runtime_worker_allocation_tests.cpp)
target_link_libraries(runtime_worker_allocation_tests PRIVATE sdv_runtime)
target_compile_options(runtime_worker_allocation_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(stage selection trace terminal postterminal)
  foreach(arm baseline l0 l3)
    add_test(NAME runtime_worker_allocation_${stage}_${arm}
      COMMAND runtime_worker_allocation_tests ${stage} ${arm})
  endforeach()
endforeach()
add_executable(runtime_admission_terminal_allocation_tests tests/runtime_admission_terminal_allocation_tests.cpp)
target_link_libraries(runtime_admission_terminal_allocation_tests PRIVATE sdv_runtime)
target_compile_options(runtime_admission_terminal_allocation_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(stage full_terminal full_trace reclaim_terminal reclaim_trace)
  foreach(arm fifo_scalar fifo_batch pcas l3)
    add_test(NAME runtime_admission_terminal_allocation_${stage}_${arm}
      COMMAND runtime_admission_terminal_allocation_tests ${stage} ${arm})
  endforeach()
endforeach()
add_executable(runtime_worker_allocation_concurrent_tests tests/runtime_worker_allocation_concurrent_tests.cpp)
target_link_libraries(runtime_worker_allocation_concurrent_tests PRIVATE sdv_runtime)
target_compile_options(runtime_worker_allocation_concurrent_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_test(NAME runtime_worker_allocation_concurrent COMMAND runtime_worker_allocation_concurrent_tests)
add_executable(runtime_admission_allocation_tests tests/runtime_admission_allocation_tests.cpp)
target_link_libraries(runtime_admission_allocation_tests PRIVATE sdv_runtime)
target_compile_options(runtime_admission_allocation_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_executable(runtime_admission_copy_exception_tests tests/runtime_admission_copy_exception_tests.cpp)
target_link_libraries(runtime_admission_copy_exception_tests PRIVATE sdv_runtime)
target_compile_options(runtime_admission_copy_exception_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(fault exception badalloc nonstd)
  add_test(NAME runtime_admission_copy_${fault}_fifo_scalar_first
    COMMAND runtime_admission_copy_exception_tests fifo_scalar first ${fault})
  foreach(arm fifo_batch pcas l3)
    foreach(position first partial)
      add_test(NAME runtime_admission_copy_${fault}_${arm}_${position}
        COMMAND runtime_admission_copy_exception_tests ${arm} ${position} ${fault})
    endforeach()
  endforeach()
endforeach()
foreach(arm fifo_batch pcas l3)
  add_test(NAME runtime_admission_allocation_reserve_${arm}_first
    COMMAND runtime_admission_allocation_tests reserve ${arm} first)
endforeach()
foreach(stage expired_terminal expired_trace)
  foreach(arm fifo_scalar fifo_batch pcas l3)
    add_test(NAME runtime_admission_allocation_${stage}_${arm}_first
      COMMAND runtime_admission_allocation_tests ${stage} ${arm} first)
  endforeach()
endforeach()
foreach(stage ledger queue trace)
  add_test(NAME runtime_admission_allocation_${stage}_fifo_scalar_first
    COMMAND runtime_admission_allocation_tests ${stage} fifo_scalar first)
  foreach(arm fifo_batch pcas l3)
    foreach(position first partial)
      add_test(NAME runtime_admission_allocation_${stage}_${arm}_${position}
        COMMAND runtime_admission_allocation_tests ${stage} ${arm} ${position})
    endforeach()
  endforeach()
endforeach()
add_executable(runtime_dispatch_allocation_tests tests/runtime_dispatch_allocation_tests.cpp)
target_link_libraries(runtime_dispatch_allocation_tests PRIVATE sdv_runtime)
target_compile_options(runtime_dispatch_allocation_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode selected id_copy event_copy disabled idle idle_clock idle_admit wait wait_clock capacity)
  add_test(NAME runtime_dispatch_allocation_${mode} COMMAND runtime_dispatch_allocation_tests ${mode})
endforeach()
add_executable(runtime_freshness_allocation_tests tests/runtime_freshness_allocation_tests.cpp)
target_link_libraries(runtime_freshness_allocation_tests PRIVATE sdv_runtime)
target_compile_options(runtime_freshness_allocation_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode first prior postterminal)
  foreach(arm l0 l3)
    add_test(NAME runtime_freshness_allocation_${mode}_${arm}
      COMMAND runtime_freshness_allocation_tests ${mode} ${arm})
    foreach(outcome stale unknown late)
      add_test(NAME runtime_freshness_allocation_${mode}_${arm}_${outcome}
        COMMAND runtime_freshness_allocation_tests ${mode} ${arm} ${outcome})
    endforeach()
  endforeach()
endforeach()

add_executable(pcas_differential_driver tests/pcas_differential_driver.cpp)
target_link_libraries(pcas_differential_driver PRIVATE sdv_runtime)

add_executable(synthetic_timestamp_driver tools/synthetic_timestamp_driver.cpp)
target_link_libraries(synthetic_timestamp_driver PRIVATE sdv_runtime)
add_executable(realclock_timestamp_driver tools/realclock_timestamp_driver.cpp)
target_link_libraries(realclock_timestamp_driver PRIVATE sdv_runtime)
target_compile_options(realclock_timestamp_driver PRIVATE -Wall -Wextra -Werror -pedantic)
target_compile_options(synthetic_timestamp_driver PRIVATE -Wall -Wextra -Werror -pedantic)
add_test(NAME synthetic_timestamp_driver_tests
  COMMAND "${CMAKE_COMMAND}" -DDRIVER=$<TARGET_FILE:synthetic_timestamp_driver>
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/synthetic_timestamp_driver_tests.cmake")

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

add_executable(mts_eq_tests tests/mts_eq_tests.cpp)
target_link_libraries(mts_eq_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_tests COMMAND mts_eq_tests)
add_executable(mts_eq_fast_boundary_tests tests/mts_eq_fast_boundary_tests.cpp)
target_link_libraries(mts_eq_fast_boundary_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_fast_boundary_tests COMMAND mts_eq_fast_boundary_tests)
add_executable(mts_eq_temporal_tests tests/mts_eq_temporal_tests.cpp)
target_link_libraries(mts_eq_temporal_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_temporal_tests COMMAND mts_eq_temporal_tests)
add_executable(mts_eq_temporal_live_tests tests/mts_eq_temporal_live_tests.cpp)
target_link_libraries(mts_eq_temporal_live_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_temporal_live_tests COMMAND mts_eq_temporal_live_tests)
add_executable(mts_eq_temporal_clock_tests tests/mts_eq_temporal_clock_tests.cpp)
target_link_libraries(mts_eq_temporal_clock_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_temporal_clock_tests COMMAND mts_eq_temporal_clock_tests)
add_executable(timestamp_capability_tests tests/timestamp_capability_tests.cpp)
target_link_libraries(timestamp_capability_tests PRIVATE sdv_runtime)
add_test(NAME timestamp_capability_tests COMMAND timestamp_capability_tests)
target_compile_options(timestamp_capability_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_executable(timestamp_origin_event_tests tests/timestamp_origin_event_tests.cpp)
target_link_libraries(timestamp_origin_event_tests PRIVATE sdv_runtime)
target_compile_options(timestamp_origin_event_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_test(NAME timestamp_origin_event_tests COMMAND timestamp_origin_event_tests)
add_executable(timestamp_identity_regression_tests tests/timestamp_identity_regression_tests.cpp)
target_link_libraries(timestamp_identity_regression_tests PRIVATE sdv_runtime)
target_compile_options(timestamp_identity_regression_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode identity early bounds throw issuerthrow planclock invalidjob)
  add_test(NAME timestamp_identity_regression_${mode} COMMAND timestamp_identity_regression_tests ${mode})
endforeach()
add_executable(runtime_thread_cpu_throw_tests tests/runtime_thread_cpu_throw_tests.cpp)
target_link_libraries(runtime_thread_cpu_throw_tests PRIVATE sdv_runtime)
target_compile_options(runtime_thread_cpu_throw_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode fallback start completion unavailable valid disabled)
  add_test(NAME runtime_thread_cpu_throw_${mode} COMMAND runtime_thread_cpu_throw_tests ${mode})
endforeach()
add_executable(runtime_thread_cpu_terminal_tests tests/runtime_thread_cpu_terminal_tests.cpp)
target_link_libraries(runtime_thread_cpu_terminal_tests PRIVATE sdv_runtime)
target_compile_options(runtime_thread_cpu_terminal_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode handler expiry late)
  add_test(NAME runtime_thread_cpu_terminal_${mode} COMMAND runtime_thread_cpu_terminal_tests ${mode})
endforeach()
add_executable(timestamp_batch_regression_tests tests/timestamp_batch_regression_tests.cpp)
target_link_libraries(timestamp_batch_regression_tests PRIVATE sdv_runtime)
target_compile_options(timestamp_batch_regression_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode legacy batch forged)
  add_test(NAME timestamp_batch_regression_${mode} COMMAND timestamp_batch_regression_tests ${mode})
endforeach()
add_executable(runtime_timestamp_provenance_tests tests/runtime_timestamp_provenance_tests.cpp)
target_link_libraries(runtime_timestamp_provenance_tests PRIVATE sdv_runtime)
add_test(NAME runtime_timestamp_provenance_tests COMMAND runtime_timestamp_provenance_tests)
target_compile_options(runtime_timestamp_provenance_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_executable(runtime_timestamp_fault_tests tests/runtime_timestamp_fault_tests.cpp)
target_link_libraries(runtime_timestamp_fault_tests PRIVATE sdv_runtime)
target_compile_options(runtime_timestamp_fault_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
foreach(mode allocation allocation_clock offset zero regression active cross reverse trace)
  add_test(NAME runtime_timestamp_fault_${mode} COMMAND runtime_timestamp_fault_tests ${mode})
endforeach()
add_executable(mts_eq_timestamp_temporal_tests tests/mts_eq_timestamp_temporal_tests.cpp)
target_link_libraries(mts_eq_timestamp_temporal_tests PRIVATE sdv_runtime)
target_compile_options(mts_eq_timestamp_temporal_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_executable(mts_eq_temporal_freshness_tests tests/mts_eq_temporal_freshness_tests.cpp)
target_link_libraries(mts_eq_temporal_freshness_tests PRIVATE sdv_runtime)
target_compile_options(mts_eq_temporal_freshness_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
add_test(NAME mts_eq_temporal_freshness_tests COMMAND mts_eq_temporal_freshness_tests)
foreach(mode valid untagged untagged_forecast foreign modified modified_release modified_actual
             modified_deadline modified_forecast_release modified_forecast_deadline modified_observed
             stale metadata revoke_region mutate_region mutate_queue_region clear_queue_trust
             mixed_freshness freshness_region)
  add_test(NAME mts_eq_timestamp_temporal_${mode} COMMAND mts_eq_timestamp_temporal_tests ${mode})
endforeach()
target_compile_options(mts_eq_temporal_clock_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
set(MTS_HISTORICAL_TEST_BINARY "" CACHE FILEPATH "Captured historical MTS temporal test binary")
set(MTS_HISTORICAL_TEST_SOURCE "" CACHE FILEPATH "Captured historical MTS temporal test source")
if(MTS_HISTORICAL_TEST_BINARY)
  if(NOT MTS_HISTORICAL_TEST_SOURCE)
    message(FATAL_ERROR "MTS_HISTORICAL_TEST_SOURCE must identify the captured historical source")
  endif()
  add_test(NAME mts_eq_historical_counterexample
    COMMAND "${CMAKE_COMMAND}"
      -DHISTORICAL_TEST_BINARY=${MTS_HISTORICAL_TEST_BINARY}
      -DHISTORICAL_TEST_SOURCE=${MTS_HISTORICAL_TEST_SOURCE}
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mts_eq_historical_counterexample.cmake")
endif()
add_executable(mts_eq_shadow_clock_tests tests/mts_eq_shadow_clock_tests.cpp)
target_link_libraries(mts_eq_shadow_clock_tests PRIVATE sdv_runtime)
add_test(NAME mts_eq_shadow_clock_tests COMMAND mts_eq_shadow_clock_tests)
target_compile_options(mts_eq_shadow_clock_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)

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
add_test(NAME mts_eq_cli_tests
  COMMAND "${CMAKE_COMMAND}" -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mts_eq_cli_tests.cmake")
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
add_test(NAME mts_eq_descriptor_allocation_failure
  COMMAND "${CMAKE_COMMAND}"
          -DRUNTIME_BASELINE=$<TARGET_FILE:runtime_baseline_descriptor_failure_test_driver>
          -DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/mts_eq_descriptor_failure.cmake"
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
  target_compile_options(mts_eq_fast_boundary_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
  target_compile_options(mts_eq_temporal_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
  target_compile_options(mts_eq_temporal_live_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
  target_compile_options(mts_eq_tests PRIVATE -UNDEBUG -Wall -Wextra -Werror -pedantic)
  foreach(target sdv_runtime runtime_scheduler_tests runtime_batch_tests runtime_release_policy_tests runtime_forecast_cache_tests runtime_release_worker_tests runtime_admission_reclaim_tests runtime_clock_failure_tests runtime_freshness_tests runtime_lifecycle_tests runtime_start_failure_tests signal_tests runtime_baseline_provenance runtime_baseline runtime_baseline_descriptor_failure_test_driver runtime_baseline_finish_failure_test_driver runtime_baseline_provenance_tests runtime_baseline_collection_tests runtime_baseline_sample_tests runtime_release_plan_tests runtime_baseline_interruption_tests)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -pedantic)
  endforeach()
endif()
