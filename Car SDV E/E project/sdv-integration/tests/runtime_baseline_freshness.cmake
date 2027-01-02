if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()
cmake_policy(SET CMP0007 NEW)

set(unknown_bundle "${TEST_ROOT}/runtime-baseline-freshness-unknown")
set(valid_bundle "${TEST_ROOT}/runtime-baseline-freshness-valid")
set(stale_bundle "${TEST_ROOT}/runtime-baseline-freshness-stale")
set(idle_bundle "${TEST_ROOT}/runtime-baseline-freshness-idle-boundary")
set(old_bundle "${TEST_ROOT}/runtime-baseline-freshness-unconfigured")
set(prework_bundle "${TEST_ROOT}/runtime-baseline-freshness-prework")
file(REMOVE_RECURSE "${unknown_bundle}" "${valid_bundle}" "${stale_bundle}"
     "${idle_bundle}"
     "${old_bundle}" "${prework_bundle}")

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-unknown 1 3 10 1 3 edf off
          10000000 10000000 --bundle-output "${unknown_bundle}"
          --result-freshness-limit-ns 5000000
          --source-sample-period-ns 1000000
          --task A,1,10000000,10000000,0,3,1,10
          --task B,1,10000000,10000000,0,2,1,10
          --task C,1,10000000,10000000,0,1,1,10
  RESULT_VARIABLE unknown_result
  ERROR_VARIABLE unknown_stderr
)
if(NOT unknown_result EQUAL 0)
  message(FATAL_ERROR "unknown freshness run failed: ${unknown_stderr}")
endif()

file(READ "${unknown_bundle}/config.json" unknown_config)
file(READ "${unknown_bundle}/manifest.json" unknown_manifest)
file(READ "${unknown_bundle}/result.csv" unknown_rows)
file(READ "${unknown_bundle}/source_samples.csv" source_rows)
foreach(expected
  "\"result_freshness_limit_ns\": 5000000"
  "\"source_sample_period_ns\": 1000000"
  "\"startup_setup_guard_ns\": 10000000"
  "\"startup_setup_gate\": \"run rejected unless all policy, forecast, index, and source setup completes no later than the guarded timeline boundary; workers remain paused until that boundary and release must complete before the first scheduled job\""
  "\"configured_clock_offset_uncertainty_ns\": null"
  "\"freshness_uncertainty_limit_ns\": null"
  "\"source_sample_generation\": \"fixed-period producer timeline rooted at a fixed guarded boundary after worker readiness; all policy, forecast, index, and source setup must complete before that boundary; generation_timestamp_ns is observed CLOCK_MONOTONIC time and is never inferred from scheduled or actual release\""
  "result_freshness_unknown_count=3"
  "result_freshness_known_count=0"
  "result_freshness_violation_rate=UNDEFINED"
  "\"result_freshness_evaluated_count\": 3"
  "\"result_freshness_known_coverage\": 0"
  "\"offered_count\": 3"
  "\"terminal_conservation_count\": 3"
  "valid_result_delivery_throughput_per_second=0"
  "measured_duration_semantics=timeline_anchor_to_successful_wait_idle_observation"
  "source_generated_event_count="
  "source_missed_event_count="
  "scheduled_setup_guard_ns=10000000"
)
  string(FIND "${unknown_config}${unknown_manifest}${unknown_stderr}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "unknown freshness evidence is missing ${expected}")
  endif()
endforeach()
string(FIND "${unknown_stderr}" "completed_jobs_per_second=" overclaim_position)
if(NOT overclaim_position EQUAL -1)
  message(FATAL_ERROR "summary retained the overclaiming completed-job throughput label")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-prework 1 3 10 1 1 edf off
          10000000 10000000 --bundle-output "${prework_bundle}"
          --admission-mode same-release-batch
          --result-freshness-limit-ns 5000000
          --source-sample-period-ns 1000000
          --task A,1,10000000,10000000,0,3,1,10
          --task B,1,10000000,10000000,0,2,1,10
          --task C,1,10000000,10000000,0,1,1,10
  RESULT_VARIABLE prework_result
  ERROR_VARIABLE prework_stderr
)
if(NOT prework_result EQUAL 0)
  message(FATAL_ERROR "pre-work freshness run failed: ${prework_stderr}")
endif()
file(READ "${prework_bundle}/result.csv" prework_rows)
string(REGEX MATCHALL "NOT_EVALUATED" prework_not_evaluated "${prework_rows}")
list(LENGTH prework_not_evaluated prework_not_evaluated_count)
if(NOT prework_not_evaluated_count EQUAL 2)
  message(FATAL_ERROR "queue-full pre-work outcomes must remain NOT_EVALUATED")
endif()

string(REGEX MATCHALL "[^\n]+" result_lines "${unknown_rows}")
string(REGEX MATCHALL "[^\n]+" source_lines "${source_rows}")
list(LENGTH result_lines result_line_count)
list(LENGTH source_lines source_line_count)
if(NOT result_line_count EQUAL 4 OR source_line_count LESS 7)
  message(FATAL_ERROR "freshness evidence must retain request rows and producer events before request preparation")
endif()
list(GET result_lines 0 result_header)
string(REPLACE "," ";" result_columns "${result_header}")
list(FIND result_columns "source_timestamp_ns" result_source_timestamp_index)
list(FIND result_columns "source_id" result_source_id_index)
list(FIND result_columns "signal_id" result_signal_id_index)
list(FIND result_columns "source_sequence" result_source_sequence_index)
list(FIND result_columns "actual_release_ns" actual_release_index)
list(FIND result_columns "result_freshness_outcome" result_outcome_index)
list(GET source_lines 0 source_header)
string(REPLACE "," ";" source_columns "${source_header}")
list(FIND source_columns "generation_timestamp_ns" generation_timestamp_index)
list(FIND source_columns "source_id" source_id_index)
list(FIND source_columns "signal_id" source_signal_id_index)
list(FIND source_columns "source_sequence" source_sequence_index)
list(FIND source_columns "event_status" event_status_index)
if(result_source_timestamp_index EQUAL -1 OR result_source_id_index EQUAL -1 OR
   result_signal_id_index EQUAL -1 OR result_source_sequence_index EQUAL -1 OR
   actual_release_index EQUAL -1 OR
   result_outcome_index EQUAL -1 OR generation_timestamp_index EQUAL -1 OR
   source_id_index EQUAL -1 OR source_signal_id_index EQUAL -1 OR
   source_sequence_index EQUAL -1 OR event_status_index EQUAL -1)
  message(FATAL_ERROR "freshness CSV schema is missing required mapped columns")
endif()
set(shared_generation_timestamp "")
foreach(row_index RANGE 1 3)
  list(GET result_lines ${row_index} result_row)
  string(REPLACE "," ";" result_fields "${result_row}")
  list(GET result_fields ${result_source_timestamp_index} result_source_timestamp)
  list(GET result_fields ${result_source_id_index} result_source_id)
  list(GET result_fields ${result_signal_id_index} result_signal_id)
  list(GET result_fields ${result_source_sequence_index} result_source_sequence)
  list(GET result_fields ${actual_release_index} actual_release)
  list(GET result_fields ${result_outcome_index} result_outcome)
  set(mapped_source_event_count 0)
  set(matched_generation_timestamp "")
  math(EXPR source_last_index "${source_line_count} - 1")
  foreach(source_row_index RANGE 1 ${source_last_index})
    list(GET source_lines ${source_row_index} source_row)
    string(REPLACE "," ";" source_fields "${source_row}")
    list(GET source_fields ${source_id_index} source_id)
    list(GET source_fields ${source_signal_id_index} source_signal_id)
    list(GET source_fields ${source_sequence_index} source_sequence)
    list(GET source_fields ${generation_timestamp_index} generation_timestamp)
    list(GET source_fields ${event_status_index} event_status)
    if(source_id STREQUAL result_source_id AND
       source_signal_id STREQUAL result_signal_id AND
       source_sequence STREQUAL result_source_sequence AND
       generation_timestamp STREQUAL result_source_timestamp AND
       event_status STREQUAL "GENERATED")
      math(EXPR mapped_source_event_count "${mapped_source_event_count} + 1")
      set(matched_generation_timestamp "${generation_timestamp}")
    endif()
  endforeach()
  if(NOT result_outcome STREQUAL "UNKNOWN" OR
     NOT mapped_source_event_count EQUAL 1 OR
      NOT result_source_timestamp LESS actual_release)
    message(FATAL_ERROR "result row does not map to its generated source event")
  endif()
  if(shared_generation_timestamp STREQUAL "")
    set(shared_generation_timestamp "${matched_generation_timestamp}")
  elseif(NOT shared_generation_timestamp STREQUAL matched_generation_timestamp)
    message(FATAL_ERROR "same-release A/B/C requests did not consume one pre-existing generation tick")
  endif()
endforeach()
foreach(expected "source_timestamp_ns" "source_clock_domain_id" "result_freshness_outcome" "CLOCK_UNCERTAINTY_INSUFFICIENT")
  string(FIND "${unknown_rows}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "freshness result rows are missing ${expected}")
  endif()
endforeach()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-idle-boundary 1 1 10 1 1 fifo on
          10000000 10000000 --bundle-output "${idle_bundle}"
          --result-freshness-limit-ns 1000000000
          --source-sample-period-ns 1000000
          --configured-clock-offset-uncertainty-ns 0
          --freshness-uncertainty-limit-ns 0
  RESULT_VARIABLE idle_result
  ERROR_VARIABLE idle_stderr
)
if(NOT idle_result EQUAL 0)
  message(FATAL_ERROR "idle-boundary freshness run failed: ${idle_stderr}")
endif()
file(STRINGS "${idle_bundle}/source_samples.csv" idle_source_lines)
file(STRINGS "${idle_bundle}/decisions.csv" idle_decision_lines)
list(GET idle_source_lines 0 idle_source_header)
list(GET idle_source_lines 1 idle_first_source_row)
string(REPLACE "," ";" idle_source_columns "${idle_source_header}")
string(REPLACE "," ";" idle_first_source_fields "${idle_first_source_row}")
list(FIND idle_source_columns "scheduled_generation_ns" idle_anchor_index)
list(GET idle_first_source_fields ${idle_anchor_index} idle_anchor_ns)
list(GET idle_decision_lines 0 idle_decision_header)
string(REPLACE "," ";" idle_decision_columns "${idle_decision_header}")
list(FIND idle_decision_columns "outcome" idle_outcome_index)
list(FIND idle_decision_columns "idle_started_ns" idle_started_index)
set(no_ready_idle_count 0)
list(REMOVE_AT idle_decision_lines 0)
foreach(idle_decision_row IN LISTS idle_decision_lines)
  string(REPLACE "," ";" idle_decision_fields "${idle_decision_row}")
  list(GET idle_decision_fields ${idle_outcome_index} idle_outcome)
  if(idle_outcome STREQUAL "NO_READY_IDLE")
    math(EXPR no_ready_idle_count "${no_ready_idle_count} + 1")
    list(GET idle_decision_fields ${idle_started_index} idle_started_ns)
    if(idle_started_ns LESS idle_anchor_ns)
      message(FATAL_ERROR "NO_READY_IDLE started before the declared measurement timeline")
    endif()
  endif()
endforeach()
if(no_ready_idle_count LESS 1)
  message(FATAL_ERROR "idle-boundary run must retain an initial NO_READY_IDLE interval")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-valid 1 1 10 1 1 fifo off
          10000000 10000000 --bundle-output "${valid_bundle}"
          --result-freshness-limit-ns 1000000000
          --source-sample-period-ns 1000000
          --configured-clock-offset-uncertainty-ns 0
          --freshness-uncertainty-limit-ns 0
  RESULT_VARIABLE valid_result
  ERROR_VARIABLE valid_stderr
)
if(NOT valid_result EQUAL 0)
  message(FATAL_ERROR "known-valid freshness run failed: ${valid_stderr}")
endif()
file(READ "${valid_bundle}/result.csv" valid_rows)
file(READ "${valid_bundle}/manifest.json" valid_manifest)
foreach(expected "VALID" "result_freshness_valid_count=1"
                 "\"result_freshness_valid_count\": 1"
                 "\"source_samples\":" "\"checksum_status\": \"AVAILABLE\"")
  string(FIND "${valid_rows}${valid_manifest}${valid_stderr}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "known-valid output is missing ${expected}")
  endif()
endforeach()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-stale 1 1 10 1 1 fifo off
          10000000 10000000 --bundle-output "${stale_bundle}"
          --result-freshness-limit-ns 1000000
          --source-sample-period-ns 20000000
          --configured-clock-offset-uncertainty-ns 0
          --freshness-uncertainty-limit-ns 0
  RESULT_VARIABLE stale_result
  ERROR_VARIABLE stale_stderr
)
if(NOT stale_result EQUAL 0)
  message(FATAL_ERROR "known-stale freshness run failed: ${stale_stderr}")
endif()
file(READ "${stale_bundle}/result.csv" stale_rows)
file(READ "${stale_bundle}/manifest.json" stale_manifest)
foreach(expected "STALE" "EXPIRED_RESULT_FRESHNESS_LIMIT"
                 "result_freshness_stale_count=1"
                 "\"result_freshness_stale_count\": 1"
                 "\"source_samples\":" "\"checksum_status\": \"AVAILABLE\"")
  string(FIND "${stale_rows}${stale_manifest}${stale_stderr}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "known-stale output is missing ${expected}")
  endif()
endforeach()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" freshness-unconfigured 1 1 10 1 1 fifo off
          10000000 10000000 --bundle-output "${old_bundle}"
  RESULT_VARIABLE old_result
  ERROR_VARIABLE old_stderr
)
if(NOT old_result EQUAL 0)
  message(FATAL_ERROR "unconfigured compatibility run failed: ${old_stderr}")
endif()
file(READ "${old_bundle}/config.json" old_config)
file(READ "${old_bundle}/result.csv" old_rows)
string(FIND "${old_config}" "\"result_freshness_limit_ns\": null" old_config_position)
string(FIND "${old_rows}" "NOT_CONFIGURED" old_row_position)
string(FIND "${old_stderr}" "completed_on_time_count=1" old_count_position)
if(old_config_position EQUAL -1 OR old_row_position EQUAL -1 OR old_count_position EQUAL -1)
  message(FATAL_ERROR "unconfigured invocation did not preserve completion behavior")
endif()
