if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Runtime executable and test root are required")
endif()

foreach(budget IN ITEMS 14 26 1000)
  set(bundle "${TEST_ROOT}/pcas-work-budget-${budget}")
  file(REMOVE_RECURSE "${bundle}")
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" work-diagnostics 1 3 1 1 3 pcas on
      200000000 200000000 --bundle-output "${bundle}"
      --admission-mode same-release-batch --lookahead-ns 100000000
      --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 200000000
      --pcas-budget 10 --pcas-stale-after-ns 1000000000
      --pcas-confidence-milli 1000 --pcas-prediction-step-budget ${budget}
      --pcas-work-diagnostics on
      --task A,1,200000000,100000000,0,0,1,1,60000000
      --task B,1,200000000,200000000,0,0,1,1,10000000
      --task C,1,200000000,10000000,50000000,0,1,1,10000000
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
  if(NOT result EQUAL 0 OR NOT EXISTS "${bundle}/manifest.json")
    message(FATAL_ERROR "PCAS work diagnostic CLI fixture failed")
  endif()
  file(READ "${bundle}/manifest.json" manifest)
  if(budget EQUAL 14)
    if(NOT manifest MATCHES "\"alternative_entries\": 1, \"alternative_completions\": 0, \"alternative_aborted\": 1")
      message(FATAL_ERROR "CLI did not retain aborted alternative work")
    endif()
  elseif(budget EQUAL 26)
    if(NOT manifest MATCHES "\"wait_entries\": 1, \"wait_completions\": 0, \"wait_aborted\": 1")
      message(FATAL_ERROR "CLI did not retain aborted WAIT work")
    endif()
  elseif(NOT manifest MATCHES "\"baseline_entries\": 1, \"baseline_completions\": 1, \"baseline_aborted\": 0, \"alternative_entries\": 1, \"alternative_completions\": 1, \"alternative_aborted\": 0, \"wait_entries\": 1, \"wait_completions\": 1, \"wait_aborted\": 0")
    message(FATAL_ERROR "CLI did not retain completed simulation work")
  endif()
endforeach()
