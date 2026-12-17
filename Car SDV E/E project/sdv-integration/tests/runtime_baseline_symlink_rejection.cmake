if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(bundle_path "${TEST_ROOT}/runtime-baseline-symlink-bundle")
set(target_path "${TEST_ROOT}/runtime-baseline-symlink-target.csv")
set(link_path "${TEST_ROOT}/runtime-baseline-symlink-output.csv")
file(REMOVE_RECURSE "${bundle_path}")
file(REMOVE "${target_path}" "${link_path}")
file(WRITE "${target_path}" "sentinel\n")
file(CREATE_LINK "${target_path}" "${link_path}" SYMBOLIC)

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-symlink-rejection 1 1 1 1 1 fifo off
          10000000 10000000 --csv-output "${link_path}"
          --bundle-output "${bundle_path}"
  RESULT_VARIABLE run_result
  OUTPUT_QUIET
  ERROR_VARIABLE run_stderr
)
if(NOT run_result EQUAL 2)
  message(FATAL_ERROR "expected symlink rejection exit 2, got ${run_result}: ${run_stderr}")
endif()
file(READ "${target_path}" target_content)
if(NOT target_content STREQUAL "sentinel\n")
  message(FATAL_ERROR "symlink target was modified")
endif()
file(READ "${bundle_path}/manifest.json" manifest)
string(FIND "${manifest}" "\"status\": \"FAIL\"" status_position)
if(status_position EQUAL -1)
  message(FATAL_ERROR "symlink rejection did not preserve a FAIL manifest")
endif()
