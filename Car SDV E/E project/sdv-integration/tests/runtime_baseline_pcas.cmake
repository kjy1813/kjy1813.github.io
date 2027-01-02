if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(alt_bundle "${TEST_ROOT}/runtime-baseline-pcas-alt-bundle")
file(REMOVE_RECURSE "${alt_bundle}")
set(pcas_tasks
    --task A,1,10000000,10000000,0,0,1,1,2000000
    --task B,1,20000000,20000000,0,0,1,1,1000000
    --task C,1,10000000,1000000,1000000,0,1,1,1000000)
set(uncertain_tasks
    --task A,1,10000000,10000000,0,0,1,1,2000000
    --task B,1,20000000,20000000,0,0,1,1,1000000
    --task C,1,10000000,1000000,100000000,0,1,1,1000000)
execute_process(
  COMMAND "${RUNTIME_BASELINE}" pcas-alt 1 3 1 1 3 pcas on
          10000000 10000000 --bundle-output "${alt_bundle}"
          --admission-mode same-release-batch --lookahead-ns 5000000
          --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 10000000
           --pcas-budget 10 --pcas-stale-after-ns 1000000000
           --pcas-prediction-step-budget 10000
          --pcas-confidence-milli 1000 ${pcas_tasks}
  RESULT_VARIABLE alt_result OUTPUT_QUIET ERROR_VARIABLE alt_stderr)
if(NOT alt_result EQUAL 0)
  message(FATAL_ERROR "PCAS configured run failed ${alt_result}: ${alt_stderr}")
endif()
file(READ "${alt_bundle}/decisions.csv" alt_decisions)
file(READ "${alt_bundle}/decisions.pcas.v2.csv" alt_pcas_decisions)
foreach(expected
    ",ALTERNATIVE,NONE,"
    ",WAIT,CONSTRAINT_UNCERTAIN,"
    "pcas_baseline_loss_ns"
    "pcas_selected_loss_ns")
  string(FIND "${alt_pcas_decisions}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "configured PCAS telemetry is missing ${expected}")
  endif()
endforeach()
string(FIND "${alt_decisions}" "pcas_baseline_loss_ns" legacy_position)
if(NOT legacy_position EQUAL -1)
  message(FATAL_ERROR "legacy decisions.csv unexpectedly contains PCAS-only columns")
endif()
file(READ "${alt_bundle}/manifest.json" alt_manifest)
if(NOT alt_manifest MATCHES "\"pcas_work_diagnostics\": null")
  message(FATAL_ERROR "PCAS work diagnostics should be disabled by default")
endif()
foreach(expected
    "decisions.pcas.v2"
    "pcas_dispatch_result")
  string(FIND "${alt_manifest}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "PCAS artifact metadata is missing ${expected}")
  endif()
endforeach()
file(READ "${alt_bundle}/config.json" alt_config)
foreach(expected
    "\"pcas_confidence_milli\": 1000"
    "\"pcas_prediction_step_budget\": 10000"
    "\"pcas_confidence_semantics\": \"CONFIGURED_UNVERIFIED")
  string(FIND "${alt_config}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "PCAS provenance is missing ${expected}")
  endif()
endforeach()

set(uncertain_bundle "${TEST_ROOT}/runtime-baseline-pcas-uncertain-bundle")
file(REMOVE_RECURSE "${uncertain_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" pcas-uncertain 1 3 1 1 3 pcas on
           10000000 10000000 --bundle-output "${uncertain_bundle}"
           --admission-mode same-release-batch --lookahead-ns 200000000
           --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 10000000
           --pcas-budget 10 --pcas-stale-after-ns 1000000000 ${uncertain_tasks}
  RESULT_VARIABLE uncertain_result OUTPUT_QUIET ERROR_VARIABLE uncertain_stderr)
if(NOT uncertain_result EQUAL 0)
  message(FATAL_ERROR "PCAS missing-confidence run failed ${uncertain_result}: ${uncertain_stderr}")
endif()

set(exhausted_bundle "${TEST_ROOT}/runtime-baseline-pcas-step-budget-bundle")
file(REMOVE_RECURSE "${exhausted_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" pcas-step-budget 1 3 1 1 3 pcas on
          10000000 10000000 --bundle-output "${exhausted_bundle}"
          --admission-mode same-release-batch --lookahead-ns 5000000
          --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 10000000
          --pcas-budget 10 --pcas-prediction-step-budget 1
          --pcas-work-diagnostics on
          --pcas-stale-after-ns 1000000000 --pcas-confidence-milli 1000 ${pcas_tasks}
  RESULT_VARIABLE exhausted_result OUTPUT_QUIET ERROR_VARIABLE exhausted_stderr)
if(NOT exhausted_result EQUAL 0)
  message(FATAL_ERROR "PCAS step-budget run failed ${exhausted_result}: ${exhausted_stderr}")
endif()
file(READ "${exhausted_bundle}/decisions.pcas.v2.csv" exhausted_decisions)
file(READ "${exhausted_bundle}/manifest.json" exhausted_manifest)
if(NOT exhausted_manifest MATCHES "\"schema\": \"pcas.work.v1\"" OR
   NOT exhausted_manifest MATCHES "\"forecast_visits\": 1, \"forecast_charged\": 1, \"alternative_attempts\": 0, \"baseline_entries\": 1, \"baseline_completions\": 0, \"baseline_aborted\": 1")
  message(FATAL_ERROR "Budget-aborted baseline diagnostic was not retained")
endif()
string(FIND "${exhausted_decisions}" ",FALLBACK_EDF,BUDGET_EXHAUSTED," exhausted_position)
if(exhausted_position EQUAL -1)
  message(FATAL_ERROR "small PCAS prediction step budget did not produce explicit BUDGET_EXHAUSTED fallback")
endif()
file(READ "${uncertain_bundle}/decisions.pcas.v2.csv" uncertain_decisions)
string(FIND "${uncertain_decisions}" ",FALLBACK_EDF,FORECAST_UNCERTAIN," uncertain_position)
if(uncertain_position EQUAL -1)
  message(FATAL_ERROR "missing confidence did not produce explicit FORECAST_UNCERTAIN fallback")
endif()

set(low_confidence_bundle "${TEST_ROOT}/runtime-baseline-pcas-low-confidence-bundle")
file(REMOVE_RECURSE "${low_confidence_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" pcas-low-confidence 1 3 1 1 3 pcas on
           10000000 10000000 --bundle-output "${low_confidence_bundle}"
           --admission-mode same-release-batch --lookahead-ns 200000000
           --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 10000000
           --pcas-budget 10 --pcas-stale-after-ns 1000000000
           --pcas-confidence-milli 500 ${uncertain_tasks}
  RESULT_VARIABLE low_confidence_result OUTPUT_QUIET
  ERROR_VARIABLE low_confidence_stderr)
if(NOT low_confidence_result EQUAL 0)
  message(FATAL_ERROR "PCAS low-confidence run failed ${low_confidence_result}: ${low_confidence_stderr}")
endif()
file(READ "${low_confidence_bundle}/decisions.pcas.v2.csv" low_confidence_decisions)
string(FIND "${low_confidence_decisions}" ",FALLBACK_EDF,FORECAST_UNCERTAIN," low_confidence_position)
if(low_confidence_position EQUAL -1)
  message(FATAL_ERROR "low configured confidence did not produce explicit FORECAST_UNCERTAIN fallback")
endif()
execute_process(
  COMMAND "${RUNTIME_BASELINE}" invalid-diagnostics 1 3 1 1 3 pcas off
          10000000 10000000 --admission-mode same-release-batch
          --lookahead-ns 5000000 --release-jitter-ns 0 --guard-ns 0
          --max-defer-ns 10000000 --pcas-stale-after-ns 1000000000
          --pcas-work-diagnostics on ${pcas_tasks}
  RESULT_VARIABLE untraced_result OUTPUT_QUIET ERROR_QUIET)
if(untraced_result EQUAL 0)
  message(FATAL_ERROR "PCAS work diagnostics accepted disabled tracing")
endif()
execute_process(
  COMMAND "${RUNTIME_BASELINE}" invalid-diagnostics 1 1 1 1 1 fifo on
          10000000 10000000 --pcas-work-diagnostics on
  RESULT_VARIABLE non_pcas_result OUTPUT_QUIET ERROR_QUIET)
if(non_pcas_result EQUAL 0)
  message(FATAL_ERROR "PCAS work diagnostics accepted a non-PCAS policy")
endif()
