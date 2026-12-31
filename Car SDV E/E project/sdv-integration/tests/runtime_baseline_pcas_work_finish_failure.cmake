cmake_policy(SET CMP0007 NEW)
cmake_policy(SET CMP0057 NEW)
if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED FAILURE_DRIVER OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Test executable and root arguments are required")
endif()

foreach(mode IN ITEMS success failure)
  set(bundle "${TEST_ROOT}/pcas-work-finish-${mode}")
  file(REMOVE_RECURSE "${bundle}")
  if(mode STREQUAL "success")
    set(executable "${RUNTIME_BASELINE}")
    set(expected_exit 0)
  else()
    set(executable "${FAILURE_DRIVER}")
    set(expected_exit 2)
  endif()
  execute_process(
    COMMAND "${executable}" finish-check 1 4 1 1 4 pcas on
      20000000 20000000 --bundle-output "${bundle}"
      --admission-mode same-release-batch --lookahead-ns 10000000
      --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 20000000
      --pcas-budget 10 --pcas-stale-after-ns 1000000000
      --pcas-confidence-milli 1000 --pcas-work-diagnostics on
      --task A,3,20000000,20000000,0,0,3,1,1000
      --task B,1,20000000,20000000,5000000,0,1,1,1000
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
  if(NOT result EQUAL expected_exit OR NOT EXISTS "${bundle}/manifest.json" OR
     NOT EXISTS "${bundle}/decisions.pcas.v2.csv")
    message(FATAL_ERROR "Artifact finalization fixture failed unexpectedly")
  endif()
  file(READ "${bundle}/manifest.json" manifest)
  if(NOT manifest MATCHES "\"trace_collection_status\": \"COMPLETE\"" OR
     NOT manifest MATCHES "\"offered_count\": 4" OR
     NOT manifest MATCHES "\"dispatch_selected_event_count\": [1-9][0-9]*")
    message(FATAL_ERROR "Fixture did not complete a nonempty PCAS collection")
  endif()
  file(STRINGS "${bundle}/decisions.pcas.v2.csv" decisions)
  set(policy_count 0)
  foreach(line IN LISTS decisions)
    if(line MATCHES "^finish-check-r1,[0-9]+,[0-9]+,(SELECTED|WAIT),")
      string(REPLACE "," ";" fields "${line}")
      list(LENGTH fields field_count)
      if(NOT field_count EQUAL 27)
        message(FATAL_ERROR "Legacy PCAS sidecar schema changed")
      endif()
      math(EXPR policy_count "${policy_count} + 1")
    endif()
  endforeach()
  if(policy_count LESS 1)
    message(FATAL_ERROR "Fixture retained no policy decisions")
  endif()
  if(mode STREQUAL "failure")
    if(NOT manifest MATCHES "\"status\": \"FAIL\"" OR
       NOT manifest MATCHES "\"exit_code\": 2" OR
       NOT manifest MATCHES "\"failure\": \"CSV output write, flush or sync failed\"" OR
       NOT manifest MATCHES "\"pcas_work_diagnostics\": null")
      message(FATAL_ERROR "Failed finalization did not retain the required null diagnostics")
    endif()
  else()
    if(NOT manifest MATCHES "\"status\": \"PASS\"" OR
       NOT manifest MATCHES "\"schema\": \"pcas.work.v1\"")
      message(FATAL_ERROR "Successful finalization lost versioned diagnostics")
    endif()
    string(REGEX MATCHALL "\\{\"run_id\": \"finish-check-r1\", \"event_sequence\": [0-9]+" records "${manifest}")
    list(LENGTH records record_count)
    if(NOT record_count EQUAL policy_count)
      message(FATAL_ERROR "Successful diagnostics did not cover retained policy decisions")
    endif()
    set(sequences "")
    foreach(record IN LISTS records)
      string(REGEX REPLACE ".*event_sequence\": " "" sequence "${record}")
      if(sequence IN_LIST sequences OR
         NOT "${decisions}" MATCHES "finish-check-r1,${sequence},[0-9]+,(SELECTED|WAIT),")
        message(FATAL_ERROR "PCAS work record did not uniquely join to a dispatch event")
      endif()
      list(APPEND sequences "${sequence}")
    endforeach()
  endif()
endforeach()
