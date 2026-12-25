if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(bundle_path "${TEST_ROOT}/runtime-baseline-failure-bundle")
set(missing_csv "${TEST_ROOT}/missing-parent/result.csv")
file(REMOVE_RECURSE "${bundle_path}" "${TEST_ROOT}/missing-parent")

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-bundle-failure 1 2 10 1 2 fifo off
          10000000 10000000 --csv-output "${missing_csv}"
          --bundle-output "${bundle_path}"
  RESULT_VARIABLE run_result
  OUTPUT_QUIET
  ERROR_VARIABLE run_stderr
)
if(NOT run_result EQUAL 2)
  message(FATAL_ERROR "expected normal failure exit 2, got ${run_result}: ${run_stderr}")
endif()

set(manifest_path "${bundle_path}/manifest.json")
if(NOT EXISTS "${manifest_path}")
  message(FATAL_ERROR "failed run did not preserve manifest.json")
endif()
file(READ "${manifest_path}" manifest)
foreach(expected
    "\"status\": \"FAIL\""
    "\"exit_code\": 2"
    "\"run_id\": \"qa-bundle-failure\""
    "\"trace_loss_count\": null"
    "\"trace_collection_status\": \"NOT_STARTED\""
    "\"failure\": \"unable to open CSV output path\"")
  string(FIND "${manifest}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "failure manifest is missing ${expected}")
  endif()
endforeach()

foreach(alias_name config.json manifest.json result.csv decisions.csv source_samples.csv)
  string(REPLACE "." "-" alias_id "${alias_name}")
  set(alias_bundle "${TEST_ROOT}/runtime-baseline-alias-${alias_id}")
  file(REMOVE_RECURSE "${alias_bundle}")
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" "qa-alias-${alias_id}" 1 1 10 1 1 fifo off
            10000000 10000000 --bundle-output "${alias_bundle}"
            --csv-output "${alias_bundle}/${alias_name}"
    RESULT_VARIABLE alias_result
    OUTPUT_QUIET
    ERROR_QUIET
  )
  if(alias_result EQUAL 0)
    message(FATAL_ERROR "external CSV alias ${alias_name} was accepted")
  endif()
  if(NOT EXISTS "${alias_bundle}/manifest.json")
    message(FATAL_ERROR "alias rejection did not preserve its failure manifest")
  endif()
endforeach()
