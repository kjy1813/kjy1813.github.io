if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(bundle_path "${TEST_ROOT}/runtime-baseline-success-bundle")
set(csv_copy "${TEST_ROOT}/runtime-baseline-success-copy.csv")
file(REMOVE_RECURSE "${bundle_path}")
file(REMOVE "${csv_copy}")

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-bundle-success 1 2 10 1 2 fifo off
          10000000 10000000 --bundle-output "${bundle_path}"
          --csv-output "${csv_copy}" --seed 17
  RESULT_VARIABLE first_result
  OUTPUT_VARIABLE first_stdout
  ERROR_VARIABLE first_stderr
)
if(NOT first_result EQUAL 0)
  message(FATAL_ERROR "successful bundle run exited ${first_result}: ${first_stderr}")
endif()

set(manifest_path "${bundle_path}/manifest.json")
set(result_path "${bundle_path}/result.csv")
set(decision_path "${bundle_path}/decisions.csv")
set(config_path "${bundle_path}/config.json")
if(NOT EXISTS "${manifest_path}" OR NOT EXISTS "${result_path}" OR
   NOT EXISTS "${decision_path}" OR NOT EXISTS "${config_path}")
  message(FATAL_ERROR "successful run did not preserve manifest.json, config.json, result.csv, and decisions.csv")
endif()
file(READ "${manifest_path}" manifest)
foreach(expected
  "\"schema_version\": 2"
    "\"status\": \"PASS\""
    "\"exit_code\": 0"
    "\"end_time_utc\": \"20"
    "\"run_id\": \"qa-bundle-success\""
    "\"workers\": 1"
    "\"queue_capacity\": 2"
    "\"seed\": 17"
    "\"trace_loss_count\": 0"
    "\"dispatch_event_count\": 0"
    "\"dispatch_event_loss_count\": 0"
    "\"dispatch_wait_event_count\": null"
    "\"dispatch_wait_duration_ns\": null"
    "\"no_ready_idle_event_count\": null"
    "\"no_ready_idle_duration_ns\": null"
    "\"no_ready_idle_event_loss_count\": null"
    "\"dispatch_result\""
    "\"trace_collection_status\": \"COMPLETE\""
    "CMake configure/build-time git observation; not a runtime-tree observation"
    "\"power_mode\": \"UNKNOWN\""
    "\"sha256\": \"")
  string(FIND "${manifest}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "manifest is missing ${expected}")
  endif()
endforeach()
file(SHA256 "${config_path}" config_hash)
string(FIND "${manifest}" "\"normalized_config_sha256\": \"${config_hash}\"" config_hash_position)
if(config_hash_position EQUAL -1)
  message(FATAL_ERROR "manifest does not contain the normalized config checksum")
endif()
file(SHA256 "${csv_copy}" csv_copy_hash)
string(FIND "${manifest}" "\"requested_csv_sha256\": \"${csv_copy_hash}\"" csv_hash_position)
if(csv_hash_position EQUAL -1)
  message(FATAL_ERROR "manifest does not contain the requested CSV checksum")
endif()
file(SHA256 "${manifest_path}" manifest_before_retry)

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-bundle-success 1 2 10 1 2 fifo off
          10000000 10000000 --bundle-output "${bundle_path}"
  RESULT_VARIABLE retry_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(retry_result EQUAL 0)
  message(FATAL_ERROR "existing run bundle was overwritten")
endif()
file(SHA256 "${manifest_path}" manifest_after_retry)
if(NOT manifest_before_retry STREQUAL manifest_after_retry)
  message(FATAL_ERROR "existing manifest changed after rejected retry")
endif()
