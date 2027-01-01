cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED SOURCE_DIR OR NOT DEFINED OUTPUT_FILE)
  message(FATAL_ERROR "SOURCE_DIR and OUTPUT_FILE are required")
endif()

set(source_revision "unknown")
if(DEFINED GIT_EXECUTABLE AND EXISTS "${GIT_EXECUTABLE}")
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse --verify HEAD
    WORKING_DIRECTORY "${SOURCE_DIR}"
    RESULT_VARIABLE revision_result
    OUTPUT_VARIABLE revision_output
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" status --porcelain -- .
    WORKING_DIRECTORY "${SOURCE_DIR}"
    RESULT_VARIABLE status_result
    OUTPUT_VARIABLE status_output
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(revision_result EQUAL 0 AND status_result EQUAL 0 AND revision_output)
    set(source_revision "${revision_output}")
    if(status_output)
      string(APPEND source_revision "-dirty")
    endif()
  endif()
endif()

get_filename_component(output_directory "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${output_directory}")
set(temporary_file "${OUTPUT_FILE}.tmp")
file(WRITE "${temporary_file}"
     "#pragma once\n#define ZONALSDV_SOURCE_REVISION \"${source_revision}\"\n")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${temporary_file}" "${OUTPUT_FILE}"
  RESULT_VARIABLE copy_result
)
file(REMOVE "${temporary_file}")
if(NOT copy_result EQUAL 0)
  message(FATAL_ERROR "Could not update ${OUTPUT_FILE}")
endif()
