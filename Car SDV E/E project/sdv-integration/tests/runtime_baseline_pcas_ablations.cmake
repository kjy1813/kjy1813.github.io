if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(tasks
    --task A,1,10000000,10000000,0,0,1,1,2000000
    --task B,1,20000000,20000000,0,0,1,1,1000000
    --task C,1,10000000,1000000,1000000,0,1,1,1000000)

function(run_ablation policy marker guard)
  string(RANDOM LENGTH 12 suffix)
  set(bundle "${TEST_ROOT}/runtime-baseline-pcas-ablation-${policy}-${suffix}")
  set(work_flags)
  if(NOT policy STREQUAL "fixed-guard-no-wait")
    set(work_flags --pcas-work-diagnostics on)
  endif()
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" "ablation-${policy}" 1 3 1 1 3 "${policy}" on
            10000000 10000000 --bundle-output "${bundle}"
            --admission-mode same-release-batch --lookahead-ns 5000000
            --release-jitter-ns 0 --guard-ns ${guard} --max-defer-ns 10000000
            --pcas-budget 10 --pcas-stale-after-ns 1000000000
            --pcas-confidence-milli 1000 ${work_flags} ${tasks}
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${policy} run failed")
  endif()
  if(work_flags)
    file(READ "${bundle}/manifest.json" work_manifest)
    if(NOT work_manifest MATCHES "\"schema\": \"pcas.work.v1\"" OR
       NOT work_manifest MATCHES "\"forecast_visits\": [0-9]+")
      message(FATAL_ERROR "${policy} did not retain versioned work diagnostics")
    endif()
  endif()
  file(READ "${bundle}/config.json" config)
  string(FIND "${config}" "\"policy_name\": \"${policy}\"" policy_position)
  if(policy_position EQUAL -1)
    message(FATAL_ERROR "${policy} exact policy name is missing from config")
  endif()
  file(READ "${bundle}/decisions.pcas.v2.csv" decisions)
  string(FIND "${decisions}" "pcas_action" action_header)
  if(policy STREQUAL "pcas-no-risk-gate")
    string(FIND "${decisions}" ",EDF_FAST_PATH," fast_path_position)
    if(NOT fast_path_position EQUAL -1)
      message(FATAL_ERROR "${policy} sidecar unexpectedly used the EDF fast path")
    endif()
  else()
    string(FIND "${config}\n${decisions}" "${marker}" marker_position)
    if(marker_position EQUAL -1)
      message(FATAL_ERROR "${policy} sidecar/config is missing observable marker ${marker}")
    endif()
  endif()
  string(FIND "${decisions}" "pcas_baseline_loss_ns" loss_header)
  if(loss_header EQUAL -1)
    message(FATAL_ERROR "${policy} sidecar is missing versioned loss telemetry")
  endif()
endfunction()

run_ablation(pcas-no-counterfactual "COUNTERFACTUAL_DISABLED" 0)
run_ablation(pcas-no-risk-gate "unused" 0)
run_ablation(pcas-no-alternative "ALTERNATIVE_DISABLED" 0)
run_ablation(pcas-no-wait "WAIT_DISABLED" 0)
run_ablation(fixed-guard-no-wait "WAIT_SUPPRESSED" 5000000)
