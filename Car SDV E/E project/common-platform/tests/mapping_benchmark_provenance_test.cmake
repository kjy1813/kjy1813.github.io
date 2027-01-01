cmake_minimum_required(VERSION 3.16)

foreach(required_variable TEST_SOURCE_DIR TEST_GENERATOR TEST_CXX_COMPILER
                          TEST_GIT_EXECUTABLE)
  if(NOT DEFINED ${required_variable} OR "${${required_variable}}" STREQUAL "")
    message(FATAL_ERROR "${required_variable} is required")
  endif()
endforeach()

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef fixture_suffix)
set(test_root "/tmp/opencode/mapping-provenance-${fixture_suffix}")
set(fixture_source "${test_root}/source with spaces")
set(fixture_build "${test_root}/build")
set(no_git_build "${test_root}/build-no-git")

function(fail_test message_text)
  file(REMOVE_RECURSE "${test_root}")
  message(FATAL_ERROR "${message_text}")
endfunction()

function(run_checked description)
  execute_process(
    COMMAND ${ARGN}
    RESULT_VARIABLE command_result
    OUTPUT_VARIABLE command_output
    ERROR_VARIABLE command_error
  )
  if(NOT command_result EQUAL 0)
    fail_test("${description} failed (${command_result}):\n${command_output}${command_error}")
  endif()
endfunction()

function(configure_fixture build_directory git_executable)
  set(configure_command
    "${CMAKE_COMMAND}"
    -S "${fixture_source}"
    -B "${build_directory}"
    -G "${TEST_GENERATOR}"
    "-DCMAKE_BUILD_TYPE=Release"
    "-DCMAKE_CXX_COMPILER=${TEST_CXX_COMPILER}"
    "-DGIT_EXECUTABLE=${git_executable}"
  )
  if(DEFINED TEST_MAKE_PROGRAM AND NOT "${TEST_MAKE_PROGRAM}" STREQUAL "")
    list(APPEND configure_command "-DCMAKE_MAKE_PROGRAM=${TEST_MAKE_PROGRAM}")
  endif()
  run_checked("fixture configure" ${configure_command})
endfunction()

function(build_fixture build_directory)
  run_checked(
    "fixture provenance targets build"
    "${CMAKE_COMMAND}" --build "${build_directory}"
    --target mapping_benchmark mapping_solver_bridge
  )
endfunction()

function(read_revision build_directory executable output_variable)
  if(executable STREQUAL "mapping_benchmark")
    set(arguments)
  else()
    set(arguments --fixture tradeoff --objective nominal --emit-model)
  endif()
  execute_process(
    COMMAND "${build_directory}/${executable}" ${arguments}
    RESULT_VARIABLE executable_result
    OUTPUT_VARIABLE executable_output
    ERROR_VARIABLE executable_error
  )
  if(NOT executable_result EQUAL 0)
    fail_test(
      "fixture ${executable} failed (${executable_result}): ${executable_error}"
    )
  endif()
  string(REGEX MATCH "\"source_revision\":\"([^\"]+)\""
         revision_match "${executable_output}")
  if(NOT revision_match)
    fail_test("fixture ${executable} omitted source_revision")
  endif()
  set(${output_variable} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

function(require_revision build_directory expected_revision description)
  foreach(executable mapping_benchmark mapping_solver_bridge)
    read_revision("${build_directory}" "${executable}" actual_revision)
    if(NOT actual_revision STREQUAL expected_revision)
      fail_test(
        "${description} ${executable}: expected '${expected_revision}', got '${actual_revision}'"
      )
    endif()
  endforeach()
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_validate.cmake")
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_sources.txt" fixture_files)
validate_fixture_sources("${TEST_SOURCE_DIR}" fixture_files)
file(MAKE_DIRECTORY "/tmp/opencode")
file(MAKE_DIRECTORY "${fixture_source}")
foreach(path IN LISTS fixture_files)
  get_filename_component(directory "${path}" DIRECTORY)
  file(MAKE_DIRECTORY "${fixture_source}/${directory}")
  file(COPY "${TEST_SOURCE_DIR}/${path}" DESTINATION "${fixture_source}/${directory}")
endforeach()
foreach(sentinel IN LISTS TEST_PRIVATE_SENTINELS)
  if(EXISTS "${fixture_source}/${sentinel}")
    fail_test("private sentinel entered copied fixture")
  endif()
endforeach()
if(DEFINED TEST_DIRTY_MARKER)
  file(READ "${fixture_source}/CMakeLists.txt" fixture_cmake)
  string(FIND "${fixture_cmake}" "${TEST_DIRTY_MARKER}" dirty_marker_position)
  if(dirty_marker_position EQUAL -1)
    fail_test("tracked dirty source contents were not copied")
  endif()
endif()

run_checked("git init" "${TEST_GIT_EXECUTABLE}" init -q "${fixture_source}")
run_checked(
  "git add fixture"
  "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}" add -- ${fixture_files}
)
run_checked(
  "git commit fixture"
  "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}"
  -c user.name=ProvenanceFixture
  -c user.email=fixture@example.invalid
  commit -q -m "fixture baseline"
)
execute_process(
  COMMAND "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}" rev-parse HEAD
  RESULT_VARIABLE initial_head_result
  OUTPUT_VARIABLE initial_head
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT initial_head_result EQUAL 0)
  fail_test("could not read initial fixture HEAD")
endif()

configure_fixture("${fixture_build}" "${TEST_GIT_EXECUTABLE}")
build_fixture("${fixture_build}")
require_revision("${fixture_build}" "${initial_head}" "initial clean build")

file(APPEND "${fixture_source}/tools/mapping_benchmark.cpp" "\n")
build_fixture("${fixture_build}")
require_revision(
  "${fixture_build}" "${initial_head}-dirty" "incremental source rebuild"
)

run_checked(
  "git add changed source"
  "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}"
  add tools/mapping_benchmark.cpp
)
run_checked(
  "git commit changed source"
  "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}"
  -c user.name=ProvenanceFixture
  -c user.email=fixture@example.invalid
  commit -q -m "fixture source change"
)
execute_process(
  COMMAND "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}" rev-parse HEAD
  RESULT_VARIABLE changed_head_result
  OUTPUT_VARIABLE changed_head
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT changed_head_result EQUAL 0)
  fail_test("could not read changed fixture HEAD")
endif()
build_fixture("${fixture_build}")
require_revision("${fixture_build}" "${changed_head}" "post-configure commit build")

file(APPEND "${fixture_source}/CMakeLists.txt" "\n# provenance fixture change\n")
build_fixture("${fixture_build}")
require_revision(
  "${fixture_build}" "${changed_head}-dirty" "tracked CMake rebuild"
)

configure_fixture("${no_git_build}" "${test_root}/git-unavailable")
build_fixture("${no_git_build}")
require_revision("${no_git_build}" "unknown" "unavailable Git build")

foreach(sentinel IN LISTS TEST_PRIVATE_SENTINELS)
  execute_process(
    COMMAND "${TEST_GIT_EXECUTABLE}" -C "${fixture_source}" log --all --format=%H -- "${sentinel}"
    RESULT_VARIABLE sentinel_log_result OUTPUT_VARIABLE sentinel_log
  )
  if(NOT sentinel_log_result EQUAL 0 OR NOT sentinel_log STREQUAL "")
    fail_test("private sentinel entered fixture commit history")
  endif()
endforeach()

file(REMOVE_RECURSE "${test_root}")
message(STATUS "mapping executable build provenance regression passed")
