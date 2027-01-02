if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "RUNTIME_BASELINE and TEST_ROOT are required")
endif()

set(default_bundle "${TEST_ROOT}/runtime-baseline-per-job-bundle")
set(batch_bundle "${TEST_ROOT}/runtime-baseline-same-release-batch-bundle")
file(REMOVE_RECURSE "${default_bundle}" "${batch_bundle}")

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-admission-default 1 1 10 1 1 fifo off
          10000000 10000000 --bundle-output "${default_bundle}"
  RESULT_VARIABLE default_result
  OUTPUT_QUIET
  ERROR_VARIABLE default_stderr
)
if(NOT default_result EQUAL 0)
  message(FATAL_ERROR "default admission run exited ${default_result}: ${default_stderr}")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-admission-batch 1 3 10 1 3 edf off
          10000000 10000000 --bundle-output "${batch_bundle}"
          --admission-mode same-release-batch
          --task A,1,10000000,8000000,0,1,1,10
          --task B,1,10000000,5000000,0,2,1,10
          --task C,1,10000000,2000000,0,3,1,10
  RESULT_VARIABLE batch_result
  OUTPUT_QUIET
  ERROR_VARIABLE batch_stderr
)
if(NOT batch_result EQUAL 0)
  message(FATAL_ERROR "same-release batch run exited ${batch_result}: ${batch_stderr}")
endif()

function(verify_bundle bundle mode)
  file(READ "${bundle}/config.json" config)
  file(READ "${bundle}/manifest.json" manifest)
  string(FIND "${config}" "\"admission_mode\": \"${mode}\"" config_position)
  string(FIND "${manifest}" "\"admission_mode\": \"${mode}\"" manifest_position)
  if(config_position EQUAL -1 OR manifest_position EQUAL -1)
    message(FATAL_ERROR "${mode} is not recorded in config and manifest")
  endif()
  file(SHA256 "${bundle}/config.json" config_hash)
  string(FIND "${manifest}" "\"normalized_config_sha256\": \"${config_hash}\"" hash_position)
  if(hash_position EQUAL -1)
    message(FATAL_ERROR "${mode} manifest does not hash its normalized config")
  endif()
endfunction()

verify_bundle("${default_bundle}" "per-job")
verify_bundle("${batch_bundle}" "same-release-batch")

file(SHA256 "${default_bundle}/config.json" default_hash)
file(SHA256 "${batch_bundle}/config.json" batch_hash)
if(default_hash STREQUAL batch_hash)
  message(FATAL_ERROR "different admission modes unexpectedly have equal config hashes")
endif()

execute_process(
  COMMAND "${RUNTIME_BASELINE}" qa-admission-invalid 1 1 10 1 1 fifo off
          10000000 10000000 --admission-mode invalid
  RESULT_VARIABLE invalid_result
  OUTPUT_QUIET
  ERROR_QUIET
)
if(invalid_result EQUAL 0)
  message(FATAL_ERROR "invalid admission mode was accepted")
endif()
