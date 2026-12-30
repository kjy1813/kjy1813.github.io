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
set(source_path "${bundle_path}/source_samples.csv")
set(config_path "${bundle_path}/config.json")
if(NOT EXISTS "${manifest_path}" OR NOT EXISTS "${result_path}" OR
   NOT EXISTS "${decision_path}" OR NOT EXISTS "${source_path}" OR
   NOT EXISTS "${config_path}")
  message(FATAL_ERROR "successful run did not preserve all declared CSV and JSON artifacts")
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
    "\"source_samples\""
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
set(no_overwrite_bundle "${TEST_ROOT}/runtime-baseline-no-overwrite-bundle")
file(REMOVE_RECURSE "${no_overwrite_bundle}")
file(SHA256 "${csv_copy}" csv_before_no_overwrite)
execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-no-overwrite 1 1 10 1 1 fifo off
          10000000 10000000 --bundle-output "${no_overwrite_bundle}"
          --csv-output "${csv_copy}"
  RESULT_VARIABLE no_overwrite_result
  OUTPUT_QUIET
  ERROR_QUIET
)
file(SHA256 "${csv_copy}" csv_after_no_overwrite)
if(no_overwrite_result EQUAL 0 OR
   NOT csv_before_no_overwrite STREQUAL csv_after_no_overwrite)
  message(FATAL_ERROR "existing external CSV was overwritten")
endif()
foreach(protected_artifact manifest.json config.json result.csv decisions.csv decisions.pcas.v2.csv source_samples.csv)
  string(REPLACE "." "-" protected_id "${protected_artifact}")
  set(protected_path "${bundle_path}/${protected_artifact}")
  set(protected_bundle "${TEST_ROOT}/runtime-baseline-protected-${protected_id}")
  file(REMOVE_RECURSE "${protected_bundle}")
  file(SHA256 "${protected_path}" protected_before)
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" "qa-protected-${protected_id}"
            1 1 10 1 1 fifo off 10000000 10000000
            --bundle-output "${protected_bundle}"
            --csv-output "${protected_path}"
    RESULT_VARIABLE protected_result
    OUTPUT_QUIET
    ERROR_QUIET
  )
  file(SHA256 "${protected_path}" protected_after)
  if(protected_result EQUAL 0 OR NOT protected_before STREQUAL protected_after)
    message(FATAL_ERROR "bundle artifact ${protected_artifact} was overwritten through --csv-output")
  endif()
endforeach()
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
