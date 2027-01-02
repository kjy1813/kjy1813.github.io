if(NOT DEFINED HISTORICAL_TEST_BINARY OR NOT DEFINED HISTORICAL_TEST_SOURCE)
  message(FATAL_ERROR "Historical test binary and source must be supplied explicitly")
endif()

file(SHA256 "${HISTORICAL_TEST_BINARY}" binary_hash)
file(SHA256 "${HISTORICAL_TEST_SOURCE}" source_hash)
if(NOT binary_hash STREQUAL "d19aa2f51bbb096c37a5ed255ddc6fff66e2d1cfabe9c3e800ec241094b52eb1" OR
   NOT source_hash STREQUAL "8891c678de7a75df915ea5bdc1267fb49bdc7f650951dfcec1694ea060d95718")
  message(FATAL_ERROR "Historical fixture identity does not match the captured binary and source")
endif()

execute_process(COMMAND "${HISTORICAL_TEST_BINARY}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "Historical live temporal counterexample test failed: ${result}")
endif()
message(STATUS "Captured historical live temporal assertions passed; this does not test the current runtime")
