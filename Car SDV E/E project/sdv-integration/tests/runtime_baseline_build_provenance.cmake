if(NOT DEFINED SDV_SOURCE_ROOT OR NOT DEFINED TEST_ROOT OR
   NOT DEFINED OUTER_GENERATOR)
  message(FATAL_ERROR "SDV_SOURCE_ROOT, TEST_ROOT, and OUTER_GENERATOR are required")
endif()

set(sandbox "${TEST_ROOT}/build-provenance-integration")
set(source_root "${sandbox}/source")
set(project_root "${source_root}/Car SDV E-E project")
set(build_root "${sandbox}/build")
file(REMOVE_RECURSE "${sandbox}")
file(MAKE_DIRECTORY "${project_root}")
file(COPY "${SDV_SOURCE_ROOT}/sdv-integration" DESTINATION "${project_root}")
file(COPY "${SDV_SOURCE_ROOT}/common-platform" DESTINATION "${project_root}")

function(run_checked description)
  execute_process(
    COMMAND ${ARGN}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE stdout
    ERROR_VARIABLE stderr
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${description} failed (${result})\nstdout:\n${stdout}\nstderr:\n${stderr}")
  endif()
endfunction()

run_checked("git init" git -C "${source_root}" init --quiet)
run_checked("git user name" git -C "${source_root}" config user.name "provenance integration test")
run_checked("git user email" git -C "${source_root}" config user.email "provenance-test.invalid")
run_checked("git add" git -C "${source_root}" add .)
run_checked("git commit" git -C "${source_root}" -c commit.gpgSign=false commit --quiet -m "clean fixture")

run_checked(
  "fixture configure"
  "${CMAKE_COMMAND}" -S "${project_root}/sdv-integration" -B "${build_root}"
  -G "${OUTER_GENERATOR}"
)
run_checked(
  "clean fixture build"
  "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
)

set(clean_bundle "${sandbox}/clean-bundle")
run_checked(
  "clean fixture run"
  "${build_root}/runtime_baseline" provenance-clean 1 1 10 1 1 fifo off
  10000000 10000000 --bundle-output "${clean_bundle}"
)
file(READ "${clean_bundle}/manifest.json" clean_manifest)
string(FIND "${clean_manifest}" "\"source_dirty\": false" clean_position)
if(clean_position EQUAL -1)
  message(FATAL_ERROR "clean build manifest did not record source_dirty=false")
endif()

set(edited_source "${project_root}/sdv-integration/tools/runtime_baseline_manifest.cpp")
file(APPEND "${edited_source}" "\n")
run_checked(
  "incremental fixture rebuild"
  "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
)

set(dirty_bundle "${sandbox}/dirty-bundle")
run_checked(
  "dirty fixture run"
  "${build_root}/runtime_baseline" provenance-dirty 1 1 10 1 1 fifo off
  10000000 10000000 --bundle-output "${dirty_bundle}"
)
file(READ "${dirty_bundle}/manifest.json" dirty_manifest)
string(FIND "${dirty_manifest}" "\"source_dirty\": true" dirty_position)
if(dirty_position EQUAL -1)
  message(FATAL_ERROR
    "incremental rebuild manifest retained stale source state; expected source_dirty=true")
endif()
string(FIND "${dirty_manifest}"
  "CMake configure/build-time git observation; not a runtime-tree observation" method_position)
if(method_position EQUAL -1)
  message(FATAL_ERROR "manifest does not distinguish build-time source state from run time")
endif()

set(generated_header
  "${build_root}/generated/runtime_baseline_build_provenance.hpp")
run_checked("commit source fixture edit" git -C "${source_root}" add .)
run_checked("commit source fixture state" git -C "${source_root}"
  -c commit.gpgSign=false commit --quiet -m "source fixture edit")
file(REMOVE "${generated_header}")
run_checked(
  "refresh clean fixture provenance"
  "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
)
foreach(cmake_input
    "${project_root}/sdv-integration/CMakeLists.txt"
    "${project_root}/common-platform/CMakeLists.txt")
  file(READ "${generated_header}" cmake_header_before)
  run_checked("CMake input delay" "${CMAKE_COMMAND}" -E sleep 2)
  file(APPEND "${cmake_input}" "\n")
  run_checked(
    "CMake provenance input rebuild"
    "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
  )
  file(READ "${generated_header}" cmake_header_after)
  if(cmake_header_before STREQUAL cmake_header_after)
    message(FATAL_ERROR
      "editing ${cmake_input} did not refresh the provenance header")
  endif()
  set(cmake_bundle "${sandbox}/cmake-input-bundle")
  file(REMOVE_RECURSE "${cmake_bundle}")
  run_checked(
    "CMake provenance input run"
    "${build_root}/runtime_baseline" provenance-cmake-input 1 1 10 1 1 fifo off
    10000000 10000000 --bundle-output "${cmake_bundle}"
  )
  file(READ "${cmake_bundle}/manifest.json" cmake_manifest)
  string(FIND "${cmake_manifest}" "\"source_dirty\": true" cmake_dirty_position)
  if(cmake_dirty_position EQUAL -1)
    message(FATAL_ERROR
      "editing ${cmake_input} rebuilt without refreshing dirty provenance")
  endif()
  run_checked("commit CMake fixture edit" git -C "${source_root}" add .)
  run_checked("commit CMake fixture state" git -C "${source_root}"
    -c commit.gpgSign=false commit --quiet -m "CMake fixture edit")
  file(REMOVE "${generated_header}")
  run_checked(
    "refresh clean CMake fixture provenance"
    "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
  )
endforeach()

file(TIMESTAMP "${generated_header}" header_timestamp_before "%s.%f" UTC)
run_checked("no-op delay" "${CMAKE_COMMAND}" -E sleep 2)
run_checked(
  "unchanged fixture rebuild"
  "${CMAKE_COMMAND}" --build "${build_root}" --target runtime_baseline
)
file(TIMESTAMP "${generated_header}" header_timestamp_after "%s.%f" UTC)
if(NOT header_timestamp_before STREQUAL header_timestamp_after)
  message(FATAL_ERROR "unchanged source tree regenerated build provenance")
endif()

set(unknown_source_root "${sandbox}/unknown-source")
set(unknown_project_root "${unknown_source_root}/Car SDV E-E project")
set(unknown_build_root "${sandbox}/unknown-build")
file(MAKE_DIRECTORY "${unknown_project_root}")
file(COPY "${SDV_SOURCE_ROOT}/sdv-integration" DESTINATION "${unknown_project_root}")
file(COPY "${SDV_SOURCE_ROOT}/common-platform" DESTINATION "${unknown_project_root}")
run_checked(
  "unknown fixture configure"
  "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${sandbox}"
  "${CMAKE_COMMAND}" -S "${unknown_project_root}/sdv-integration"
  -B "${unknown_build_root}" -G "${OUTER_GENERATOR}"
)
run_checked(
  "unknown fixture build"
  "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${sandbox}"
  "${CMAKE_COMMAND}" --build "${unknown_build_root}" --target runtime_baseline
)
set(unknown_bundle "${sandbox}/unknown-bundle")
run_checked(
  "unknown fixture run"
  "${unknown_build_root}/runtime_baseline" provenance-unknown 1 1 10 1 1 fifo off
  10000000 10000000 --bundle-output "${unknown_bundle}"
)
file(READ "${unknown_bundle}/manifest.json" unknown_manifest)
foreach(expected "\"source_commit\": null" "\"source_dirty\": null")
  string(FIND "${unknown_manifest}" "${expected}" unknown_position)
  if(unknown_position EQUAL -1)
    message(FATAL_ERROR "unknown Git fixture manifest is missing ${expected}")
  endif()
endforeach()
