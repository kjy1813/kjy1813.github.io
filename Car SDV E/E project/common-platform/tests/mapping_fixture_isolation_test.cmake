cmake_minimum_required(VERSION 3.16)

foreach(required_variable TEST_SOURCE_DIR TEST_GENERATOR TEST_CXX_COMPILER TEST_GIT_EXECUTABLE)
  if(NOT DEFINED ${required_variable} OR "${${required_variable}}" STREQUAL "")
    message(FATAL_ERROR "${required_variable} is required")
  endif()
endforeach()

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef suffix)
set(root "/tmp/opencode/mapping-isolation-${suffix}")
set(source "${root}/curated source")
set(export_source "${root}/export source")
include("${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_validate.cmake")
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_sources.txt" paths)
validate_fixture_sources("${TEST_SOURCE_DIR}" paths)
file(MAKE_DIRECTORY "${source}")
foreach(path IN LISTS paths)
  get_filename_component(directory "${path}" DIRECTORY)
  file(MAKE_DIRECTORY "${source}/${directory}")
  file(COPY "${TEST_SOURCE_DIR}/${path}" DESTINATION "${source}/${directory}")
endforeach()
execute_process(COMMAND "${TEST_GIT_EXECUTABLE}" init -q "${source}"
  RESULT_VARIABLE init_result)
execute_process(COMMAND "${TEST_GIT_EXECUTABLE}" -C "${source}" add -- ${paths}
  RESULT_VARIABLE add_result)
if(NOT init_result EQUAL 0 OR NOT add_result EQUAL 0)
  file(REMOVE_RECURSE "${root}")
  message(FATAL_ERROR "cannot stage curated source allowlist")
endif()
execute_process(
  COMMAND "${TEST_GIT_EXECUTABLE}" -C "${source}"
    -c user.name=ProvenanceFixture -c user.email=fixture@example.invalid
    commit -q -m "synthetic source baseline"
  RESULT_VARIABLE commit_result
)
if(NOT commit_result EQUAL 0)
  file(REMOVE_RECURSE "${root}")
  message(FATAL_ERROR "cannot commit synthetic source baseline")
endif()
file(APPEND "${source}/CMakeLists.txt" "\n# curated dirty source marker\n")
file(WRITE "${source}/src/private-staged.cpp" "synthetic staged sentinel\n")
execute_process(COMMAND "${TEST_GIT_EXECUTABLE}" -C "${source}" add -- src/private-staged.cpp
  RESULT_VARIABLE sentinel_add_result)
if(NOT sentinel_add_result EQUAL 0)
  message(FATAL_ERROR "cannot stage synthetic sentinel")
endif()
file(WRITE "${source}/src/private-untracked.cpp" "synthetic untracked sentinel\n")
foreach(path IN LISTS paths)
  get_filename_component(directory "${path}" DIRECTORY)
  file(MAKE_DIRECTORY "${export_source}/${directory}")
  file(COPY "${source}/${path}" DESTINATION "${export_source}/${directory}")
endforeach()
file(COPY "${CMAKE_CURRENT_LIST_DIR}/mapping_benchmark_provenance_test.cmake"
          "${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_sources.txt"
          "${CMAKE_CURRENT_LIST_DIR}/mapping_fixture_validate.cmake"
     DESTINATION "${export_source}/tests")
foreach(case staged export)
  if(case STREQUAL "staged")
    set(case_source "${source}")
    set(sentinel "src/private-staged.cpp;src/private-untracked.cpp")
  else()
    set(case_source "${export_source}")
    set(sentinel "src/private-untracked.cpp")
    file(WRITE "${export_source}/${sentinel}" "synthetic export sentinel\n")
  endif()
  if(case STREQUAL "export")
    set(provenance_script "${export_source}/tests/mapping_benchmark_provenance_test.cmake")
  else()
    set(provenance_script "${CMAKE_CURRENT_LIST_DIR}/mapping_benchmark_provenance_test.cmake")
  endif()
  execute_process(
  COMMAND "${CMAKE_COMMAND}"
    "-DTEST_SOURCE_DIR=${case_source}"
    "-DTEST_GENERATOR=${TEST_GENERATOR}"
    "-DTEST_MAKE_PROGRAM=${TEST_MAKE_PROGRAM}"
    "-DTEST_CXX_COMPILER=${TEST_CXX_COMPILER}"
    "-DTEST_GIT_EXECUTABLE=${TEST_GIT_EXECUTABLE}"
    "-DTEST_PRIVATE_SENTINELS=${sentinel}"
    "-DTEST_DIRTY_MARKER=curated dirty source marker"
    -P "${provenance_script}"
  RESULT_VARIABLE ${case}_result
  OUTPUT_FILE "${root}/${case}.stdout.log"
  ERROR_FILE "${root}/${case}.stderr.log"
  )
endforeach()
set(export_configure_command
  "${CMAKE_COMMAND}" -S "${export_source}" -B "${root}/export build"
  -G "${TEST_GENERATOR}" "-DCMAKE_CXX_COMPILER=${TEST_CXX_COMPILER}"
  "-DGIT_EXECUTABLE=${TEST_GIT_EXECUTABLE}"
)
if(DEFINED TEST_MAKE_PROGRAM AND NOT "${TEST_MAKE_PROGRAM}" STREQUAL "")
  list(APPEND export_configure_command "-DCMAKE_MAKE_PROGRAM=${TEST_MAKE_PROGRAM}")
endif()
execute_process(
  COMMAND ${export_configure_command}
  RESULT_VARIABLE export_configure_result
  OUTPUT_FILE "${root}/export-configure.stdout.log"
  ERROR_FILE "${root}/export-configure.stderr.log"
)
if(export_configure_result EQUAL 0)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${root}/export build" --target mapping_benchmark
    RESULT_VARIABLE export_build_result
    OUTPUT_FILE "${root}/export-build.stdout.log"
    ERROR_FILE "${root}/export-build.stderr.log"
  )
else()
  set(export_build_result 1)
endif()
if(export_build_result EQUAL 0)
  execute_process(COMMAND "${root}/export build/mapping_benchmark"
    RESULT_VARIABLE export_run_result OUTPUT_VARIABLE export_output)
  if(NOT export_run_result EQUAL 0 OR NOT export_output MATCHES "\"source_revision\":\"unknown\"")
    set(export_build_result 1)
  endif()
endif()
file(REMOVE_RECURSE "${source}" "${export_source}" "${root}/export build")
message(STATUS "fixture isolation evidence: ${root}")
if(NOT staged_result EQUAL 0 OR NOT export_result EQUAL 0 OR NOT export_build_result EQUAL 0)
  message(FATAL_ERROR "fixture isolation regression failed (staged=${staged_result}, export=${export_result}, export build=${export_build_result})")
endif()
