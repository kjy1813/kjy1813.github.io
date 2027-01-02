if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Runtime executable and test root are required")
endif()

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef suffix)
foreach(level RANGE 1 3)
  foreach(step RANGE 1 2)
    set(bundle "${TEST_ROOT}/mts-descriptor-${suffix}-${level}-${step}")
    execute_process(
      COMMAND "${RUNTIME_BASELINE}" mts-descriptor 1 2 1 1 2 pcas on
        20000000 20000000 --bundle-output "${bundle}"
        --admission-mode same-release-batch --lookahead-ns 10000000
        --release-jitter-ns 0 --guard-ns 0 --max-defer-ns 20000000
        --pcas-budget 10 --pcas-stale-after-ns 1000000000
        --pcas-confidence-milli 1000 --mts-eq-level "l${level}"
        --mts-eq-recovery on --seed ${step}
        --task A,1,20000000,20000000,0,0,1,1,1000
        --task B,1,20000000,20000000,5000000,0,1,1,1000
      RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE driver_stderr)
    if(NOT result EQUAL 0)
      message(FATAL_ERROR "MTS level ${level}, allocation failure ${step} did not fall back: exit ${result}")
    endif()
    file(READ "${bundle}/manifest.json" manifest)
    if(NOT driver_stderr MATCHES "mts_eq_descriptor_allocation_failure=reference_fallback" OR
       NOT manifest MATCHES "\"status\": \"PASS\"" OR
       NOT manifest MATCHES "\"offered_count\": 2" OR
       NOT manifest MATCHES "\"terminal_conservation_count\": 2" OR
       NOT manifest MATCHES "\"static_periodic_metadata_counters\": \\{\"builds\": 0, \"queries\": 0, \"fallbacks\": [1-9][0-9]*\\}" OR
       NOT manifest MATCHES "\"incremental_periodic_index_counters\": \\{\"builds\": 0, \"queries\": 0," OR
       NOT manifest MATCHES "\"mts_eq_counters\": \\{\"recoveries\": 0, \"boundary_hits\": 0\\}")
      message(FATAL_ERROR "MTS level ${level}, allocation failure ${step} did not use the reference path")
    endif()
    if(level GREATER 1 AND
       NOT manifest MATCHES "\"incremental_periodic_index_counters\": \\{\"builds\": 0, \"queries\": 0, \"removals\": 0, \"fallbacks\": [1-9][0-9]*,")
      message(FATAL_ERROR "MTS level ${level}, allocation failure ${step} did not use the reference index")
    endif()
  endforeach()
endforeach()
