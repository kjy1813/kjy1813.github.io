if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(bundle_path "${TEST_ROOT}/runtime-baseline-release-policy-bundle")
file(REMOVE_RECURSE "${bundle_path}")

set(policy_arguments
    --admission-mode same-release-batch
    --lookahead-ns 2000000
    --release-jitter-ns 100000
    --guard-ns 10000
    --max-defer-ns 500000
    --task A,1,10000000,8000000,0,1,1,10,619000
    --task B,1,10000000,5000000,0,2,1,10,1446000
    --task C,1,10000000,2000000,100000,3,1,10,828000)

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-release-policy 1 3 10 1 3 cost-slack on
          10000000 10000000 --bundle-output "${bundle_path}"
          ${policy_arguments}
  RESULT_VARIABLE run_result
  OUTPUT_QUIET
  ERROR_VARIABLE run_stderr
)
if(NOT run_result EQUAL 0)
  message(FATAL_ERROR "release-aware CLI run exited ${run_result}: ${run_stderr}")
endif()

file(READ "${bundle_path}/config.json" config)
foreach(expected
    "\"policy\": \"cost-slack\""
    "\"lookahead_ns\": 2000000"
    "\"release_jitter_ns\": 100000"
    "\"guard_ns\": 10000"
    "\"max_defer_ns\": 500000"
    "\"estimated_cost_ns\": 619000"
    "\"estimated_cost_semantics\": \"configured_not_measured_execution\""
    "\"individual_feasibility_guarantee\": false")
  string(FIND "${config}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "release-aware config is missing ${expected}")
  endif()
endforeach()

file(STRINGS "${bundle_path}/result.csv" result_rows)
list(LENGTH result_rows result_row_count)
if(NOT result_row_count EQUAL 4)
  message(FATAL_ERROR "release-aware run did not emit exactly three terminal rows")
endif()

list(GET result_rows 0 result_header)
foreach(column decision_started_ns decision_completed_ns decision_duration_ns)
  string(FIND "${result_header}" "${column}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "release-aware result is missing ${column}")
  endif()
endforeach()

set(fixed_bundle_path "${TEST_ROOT}/runtime-baseline-fixed-guard-bundle")
file(REMOVE_RECURSE "${fixed_bundle_path}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-fixed-guard 1 3 10 1 3 fixed-guard on
          10000000 10000000 --bundle-output "${fixed_bundle_path}"
            --admission-mode same-release-batch --lookahead-ns 5000000
            --release-jitter-ns 100000 --guard-ns 5000000 --max-defer-ns 5000000
          --task A,1,10000000,8000000,0,1,1,10
          --task B,1,10000000,5000000,0,2,1,10
           --task C,1,10000000,2000000,5000000,3,1,10
  RESULT_VARIABLE fixed_result
  OUTPUT_QUIET
  ERROR_VARIABLE fixed_stderr
)
if(NOT fixed_result EQUAL 0)
  message(FATAL_ERROR "fixed-guard CLI run exited ${fixed_result}: ${fixed_stderr}")
endif()
file(READ "${fixed_bundle_path}/config.json" fixed_config)
foreach(expected
    "\"policy\": \"fixed-guard\""
    "\"policy_cost_basis\": \"fixed_release_guard_without_cost_estimates\""
    "\"decision_duration_semantics\": \"under_lock_next_dispatch_only\""
    "\"individual_feasibility_guarantee\": false")
  string(FIND "${fixed_config}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "fixed-guard config is missing ${expected}")
  endif()
endforeach()
if(NOT EXISTS "${fixed_bundle_path}/decisions.csv")
  message(FATAL_ERROR "fixed-guard run did not preserve decisions.csv")
endif()
file(READ "${fixed_bundle_path}/decisions.csv" fixed_decisions)
foreach(expected
    "requested_wake_ns"
    "actual_resume_ns"
    "wait_duration_ns"
    "wake_reason"
    "idle_started_ns"
    "no_ready_idle_duration_ns"
    ",NO_READY_IDLE,"
    ",WAIT,"
    ",SELECTED,")
  string(FIND "${fixed_decisions}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "fixed-guard dispatch telemetry is missing ${expected}")
  endif()
endforeach()
file(READ "${fixed_bundle_path}/manifest.json" fixed_manifest)
foreach(expected
    "\"dispatch_event_count\": 4"
    "\"dispatch_selected_event_count\": 3"
    "\"dispatch_wait_event_count\": 1"
    "\"dispatch_event_loss_count\": 0"
    "\"no_ready_idle_event_loss_count\": 0")
  string(FIND "${fixed_manifest}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "fixed-guard manifest aggregation is missing ${expected}")
  endif()
endforeach()
if(NOT fixed_manifest MATCHES "\"dispatch_wait_duration_ns\": [1-9][0-9]*" OR
   NOT fixed_manifest MATCHES "\"no_ready_idle_event_count\": [1-9][0-9]*" OR
   NOT fixed_manifest MATCHES "\"no_ready_idle_duration_ns\": [1-9][0-9]*")
  message(FATAL_ERROR "fixed-guard manifest does not separately aggregate positive WAIT and NO_READY_IDLE intervals")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-fixed-invalid-bounds 1 1 10 1 1 fixed-guard off
          10000000 10000000 --admission-mode same-release-batch
          --lookahead-ns 999 --release-jitter-ns 0 --guard-ns 1000
          --max-defer-ns 500000 --task A,1,10000000,8000000,0,1,1,10
  RESULT_VARIABLE fixed_invalid_bounds_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(fixed_invalid_bounds_result EQUAL 0)
  message(FATAL_ERROR "fixed-guard CLI accepted lookahead shorter than guard")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-release-multiworker 1 3 10 2 3 release-edf off
          10000000 10000000 ${policy_arguments}
  RESULT_VARIABLE multiworker_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(multiworker_result EQUAL 0)
  message(FATAL_ERROR "release-aware CLI accepted unsupported multiple workers")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-release-no-estimate 1 1 10 1 1 release-edf off
          10000000 10000000 --admission-mode same-release-batch
          --lookahead-ns 2000000 --release-jitter-ns 100000
          --guard-ns 10000 --max-defer-ns 500000
          --task A,1,10000000,8000000,0,1,1,10
  RESULT_VARIABLE estimate_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(estimate_result EQUAL 0)
  message(FATAL_ERROR "release-aware CLI accepted a missing cost estimate")
endif()
