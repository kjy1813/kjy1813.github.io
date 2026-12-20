cmake_policy(SET CMP0007 NEW)

set(bundle "${TEST_ROOT}/runtime-baseline-contention-bundle")
file(REMOVE_RECURSE "${bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-contention 1 8 1000000 1 2 static-priority on 1000000 1000000
          --bundle-output "${bundle}"
          --seed 17
          --trace-capacity 64
          --task control,2,1000000,400000,0,9,2,1000000
          --task perception,2,3000000,2000000,0,3,2,1000000
          --task logging,2,5000000,5000000,1000000,1,1,1000000
          --task health,2,2000000,1000000,0,7,2,1000000
  RESULT_VARIABLE result
  OUTPUT_QUIET
  ERROR_VARIABLE stderr
)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "contention CLI failed: ${result}\n${stderr}")
endif()
file(READ "${bundle}/config.json" config)
foreach(expected
    "\"task_id\": \"control\""
    "\"task_id\": \"perception\""
    "\"task_id\": \"logging\""
    "\"task_id\": \"health\""
    "\"trace_capacity\": 64"
    "\"release_model\": \"burst groups at phase + group_index * period\"")
  string(FIND "${config}" "${expected}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "normalized config missing ${expected}")
  endif()
endforeach()
file(READ "${bundle}/manifest.json" manifest)
if(NOT manifest MATCHES "\"status\": \"PASS\"" OR
   NOT manifest MATCHES "\"result_delivery_semantics\": \"synchronous handler return; no independent delivery event\"")
  message(FATAL_ERROR "manifest does not preserve completion semantics")
endif()
file(READ "${bundle}/result.csv" rows)
foreach(column enqueue_ns dequeue_ns worker_start_ns terminal_ns
               worker_wall_interval_ns worker_thread_cpu_interval_ns stage_status
               trace_terminal_ns enqueue_event_sequence dequeue_event_sequence
               worker_start_event_sequence terminal_event_sequence enqueue_order
               enqueue_queue_depth dequeue_queue_depth worker_start_queue_depth
               terminal_queue_depth enqueue_active_workers dequeue_active_workers
               worker_start_active_workers terminal_active_workers
               observed_queue_depth_high_water telemetry_status
               decision_started_ns decision_completed_ns decision_duration_ns)
  if(NOT rows MATCHES "${column}")
    message(FATAL_ERROR "result rows missing ${column}")
  endif()
endforeach()
if(NOT rows MATCHES "DROPPED_QUEUE_FULL")
  message(FATAL_ERROR "fixture did not create observable queue contention")
endif()
if(NOT rows MATCHES ",COMPLETE,[0-9]+,[0-9]+,[0-9]+\n" OR
   NOT manifest MATCHES "\"observed_queue_depth_high_water\": [1-9][0-9]*" OR
   NOT manifest MATCHES "\"telemetry_status\": \"COMPLETE\"")
  message(FATAL_ERROR "complete trace does not expose complete queue telemetry")
endif()

if(NOT manifest MATCHES
   "\"clock_source_api\": \"clock_gettime\\(CLOCK_MONOTONIC\\)\"")
  message(FATAL_ERROR "manifest does not identify the shared wall-clock API")
endif()

function(csv_field csv_path field_name output)
  file(STRINGS "${csv_path}" csv_lines LIMIT_COUNT 2)
  list(GET csv_lines 0 header)
  list(GET csv_lines 1 first_row)
  string(REPLACE "," ";" headers "${header}")
  string(REPLACE "," ";" fields "${first_row}")
  list(FIND headers "${field_name}" field_index)
  if(field_index EQUAL -1)
    message(FATAL_ERROR "CSV field ${field_name} is absent")
  endif()
  list(GET fields ${field_index} value)
  set(${output} "${value}" PARENT_SCOPE)
endfunction()

set(disabled_bundle "${TEST_ROOT}/runtime-baseline-trace-disabled-bundle")
file(REMOVE_RECURSE "${disabled_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-trace-disabled 1 1 10 1 1 fifo off
          1000000 1000000 --bundle-output "${disabled_bundle}"
  RESULT_VARIABLE disabled_result
  OUTPUT_QUIET
  ERROR_VARIABLE disabled_stderr
)
if(NOT disabled_result EQUAL 0)
  message(FATAL_ERROR "trace-disabled CLI failed: ${disabled_result}\n${disabled_stderr}")
endif()
file(READ "${disabled_bundle}/result.csv" disabled_rows)
file(READ "${disabled_bundle}/manifest.json" disabled_manifest)
csv_field("${disabled_bundle}/result.csv" "terminal_ns" disabled_terminal_ns)
csv_field("${disabled_bundle}/result.csv" "trace_terminal_ns" disabled_trace_terminal_ns)
csv_field("${disabled_bundle}/result.csv" "telemetry_status" disabled_telemetry_status)
if(disabled_terminal_ns STREQUAL "" OR NOT disabled_trace_terminal_ns STREQUAL "" OR
   NOT disabled_telemetry_status STREQUAL "TRACE_DISABLED" OR
   NOT disabled_manifest MATCHES "\"no_ready_idle_event_count\": null" OR
   NOT disabled_manifest MATCHES "\"no_ready_idle_duration_ns\": null" OR
   NOT disabled_manifest MATCHES "\"dispatch_wait_event_count\": null")
  message(FATAL_ERROR
    "canonical terminal must survive with trace terminal absent and disabled telemetry explicit")
endif()
if(NOT rows MATCHES "DROPPED_QUEUE_FULL,0")
  message(FATAL_ERROR "unexecuted queue-full jobs must retain checksum zero")
endif()

set(loss_bundle "${TEST_ROOT}/runtime-baseline-trace-loss-bundle")
file(REMOVE_RECURSE "${loss_bundle}")
execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-trace-loss 1 1 10 1 1 fifo on 1000000 1000000
          --bundle-output "${loss_bundle}" --trace-capacity 1
  RESULT_VARIABLE loss_result
  OUTPUT_QUIET
  ERROR_VARIABLE loss_stderr
)
if(NOT loss_result EQUAL 0)
  message(FATAL_ERROR "trace-loss CLI failed: ${loss_result}\n${loss_stderr}")
endif()
file(READ "${loss_bundle}/result.csv" loss_rows)
file(READ "${loss_bundle}/manifest.json" loss_manifest)
if(NOT loss_rows MATCHES "TRACE_LOSS" OR
   NOT loss_manifest MATCHES "\"trace_loss_count\": 3")
  message(FATAL_ERROR "trace loss is not explicit in raw rows and manifest")
endif()
csv_field("${loss_bundle}/result.csv" "terminal_ns" loss_terminal_ns)
csv_field("${loss_bundle}/result.csv" "trace_terminal_ns" loss_trace_terminal_ns)
csv_field("${loss_bundle}/result.csv" "telemetry_status" loss_telemetry_status)
csv_field("${loss_bundle}/result.csv" "observed_queue_depth_high_water" loss_high_water)
if(loss_terminal_ns STREQUAL "" OR NOT loss_trace_terminal_ns STREQUAL "" OR
   NOT loss_telemetry_status STREQUAL "TRACE_LOSS" OR loss_high_water STREQUAL "")
  message(FATAL_ERROR
    "trace loss must retain canonical terminal and observed high-water with incompleteness")
endif()
