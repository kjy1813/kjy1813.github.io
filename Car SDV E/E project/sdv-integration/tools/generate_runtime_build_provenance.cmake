foreach(required
    RUNTIME_REPOSITORY_ROOT
    RUNTIME_PROVENANCE_TEMPLATE
    RUNTIME_PROVENANCE_OUTPUT
    RUNTIME_CMAKE_GENERATOR
    RUNTIME_BUILD_TYPE
    RUNTIME_COMPILER_ID
    RUNTIME_COMPILER_VERSION)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "${required} is required")
  endif()
endforeach()

function(escape_cpp_string input output)
  set(value "${input}")
  string(REPLACE "\\" "\\\\" value "${value}")
  string(REPLACE "\"" "\\\"" value "${value}")
  string(REPLACE "\n" "\\n" value "${value}")
  set(${output} "${value}" PARENT_SCOPE)
endfunction()

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env GIT_MASTER=1 git
          -C "${RUNTIME_REPOSITORY_ROOT}" rev-parse HEAD
  RESULT_VARIABLE source_commit_result
  OUTPUT_VARIABLE source_commit
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env GIT_MASTER=1 git
          -C "${RUNTIME_REPOSITORY_ROOT}" status --porcelain
  RESULT_VARIABLE source_dirty_result
  OUTPUT_VARIABLE source_status
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)

if(source_commit_result EQUAL 0)
  set(RUNTIME_SOURCE_COMMIT "${source_commit}")
  set(RUNTIME_SOURCE_COMMIT_KNOWN true)
else()
  set(RUNTIME_SOURCE_COMMIT "")
  set(RUNTIME_SOURCE_COMMIT_KNOWN false)
endif()
if(NOT source_dirty_result EQUAL 0)
  set(RUNTIME_SOURCE_DIRTY_JSON "null")
elseif(source_status STREQUAL "")
  set(RUNTIME_SOURCE_DIRTY_JSON "false")
else()
  set(RUNTIME_SOURCE_DIRTY_JSON "true")
endif()

string(TIMESTAMP RUNTIME_SOURCE_CAPTURE_TIME "%Y-%m-%dT%H:%M:%SZ" UTC)
escape_cpp_string("${RUNTIME_SOURCE_COMMIT}" RUNTIME_SOURCE_COMMIT_ESCAPED)
escape_cpp_string("${RUNTIME_SOURCE_CAPTURE_TIME}" RUNTIME_SOURCE_CAPTURE_TIME_ESCAPED)
escape_cpp_string("${RUNTIME_CMAKE_GENERATOR}" RUNTIME_CMAKE_GENERATOR_ESCAPED)
escape_cpp_string("${RUNTIME_BUILD_TYPE}" RUNTIME_BUILD_TYPE_ESCAPED)
escape_cpp_string("${RUNTIME_COMPILER_ID}" RUNTIME_COMPILER_ID_ESCAPED)
escape_cpp_string("${RUNTIME_COMPILER_VERSION}" RUNTIME_COMPILER_VERSION_ESCAPED)

get_filename_component(output_directory "${RUNTIME_PROVENANCE_OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${output_directory}")
configure_file(
  "${RUNTIME_PROVENANCE_TEMPLATE}"
  "${RUNTIME_PROVENANCE_OUTPUT}"
  @ONLY
)
