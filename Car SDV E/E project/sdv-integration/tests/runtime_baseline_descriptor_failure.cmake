if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Runtime executable and test root are required")
endif()

foreach(arm IN ITEMS static incremental both)
 foreach(step IN ITEMS 1 2)
  set(bundle "${TEST_ROOT}/descriptor-allocation-failure-${arm}-${step}")
  file(REMOVE_RECURSE "${bundle}")
  if(arm STREQUAL "both")
    set(arm_flags --pcas-static-periodic on --pcas-incremental-periodic on)
  else()
    set(arm_flags --pcas-${arm}-periodic on)
  endif()
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" descriptor-failure 1 2 1 1 2 pcas on
      20000000 20000000 --bundle-output "${bundle}"
      --admission-mode same-release-batch --lookahead-ns 10000000
      --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 20000000
      --pcas-budget 10 --pcas-stale-after-ns 1000000000
      --pcas-confidence-milli 1000 ${arm_flags} --seed ${step}
      --task A,1,20000000,20000000,0,0,1,1,1000
      --task B,1,20000000,20000000,5000000,0,1,1,1000
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
  if(NOT result EQUAL 2 OR NOT EXISTS "${bundle}/manifest.json")
    message(FATAL_ERROR "Descriptor allocation failure did not finalize cleanly")
  endif()
  file(READ "${bundle}/manifest.json" manifest)
  if(NOT manifest MATCHES "\"status\": \"FAIL\"" OR
     NOT manifest MATCHES "\"exit_code\": 2" OR
     NOT manifest MATCHES "\"failure\": \"PERIODIC_DESCRIPTOR_ALLOCATION_FAILED\"" OR
     NOT manifest MATCHES "\"trace_collection_status\": \"PARTIAL\"")
    message(FATAL_ERROR "Descriptor allocation failure classification was not retained")
  endif()
 endforeach()
endforeach()

set(control_bundle "${TEST_ROOT}/descriptor-allocation-failure-disabled-control")
file(REMOVE_RECURSE "${control_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" descriptor-control 1 1 1 1 1 pcas on
    20000000 20000000 --bundle-output "${control_bundle}"
    --admission-mode same-release-batch --lookahead-ns 10000000
    --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 20000000
    --pcas-budget 10 --pcas-stale-after-ns 1000000000
    --pcas-confidence-milli 1000 --seed 2
    --task A,1,20000000,20000000,0,0,1,1,1000
  RESULT_VARIABLE control_result OUTPUT_QUIET ERROR_QUIET)
if(NOT control_result EQUAL 0 OR NOT EXISTS "${control_bundle}/manifest.json")
  message(FATAL_ERROR "Disabled descriptor arms did not preserve normal execution")
endif()
file(READ "${control_bundle}/manifest.json" control_manifest)
if(NOT control_manifest MATCHES "\"status\": \"PASS\"")
  message(FATAL_ERROR "Disabled descriptor control did not finalize successfully")
endif()
