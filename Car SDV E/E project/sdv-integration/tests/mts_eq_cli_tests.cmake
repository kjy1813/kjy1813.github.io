if(NOT DEFINED RUNTIME_BASELINE OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Missing runtime or test root")
endif()
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef suffix)
foreach(level RANGE 0 3)
  set(bundle "${TEST_ROOT}/mts-eq-functional-${suffix}-${level}")
  execute_process(
    COMMAND "${RUNTIME_BASELINE}" mts-cli 1 1 1 1 1 pcas on 10000000 10000000
      --bundle-output "${bundle}" --admission-mode same-release-batch
      --lookahead-ns 10000000 --release-jitter-ns 10000000
      --guard-ns 0 --max-defer-ns 10000000 --pcas-stale-after-ns 1000000000
      --pcas-confidence-milli 1000 --mts-eq-level "l${level}"
      --mts-eq-recovery on --mts-eq-observe on
      --task A,1,10000000,10000000,0,0,1,1,1000
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "MTS level ${level} CLI invocation failed")
  endif()
  file(READ "${bundle}/config.json" config)
  file(READ "${bundle}/manifest.json" manifest)
  file(READ "${bundle}/result.csv" records)
  if(NOT config MATCHES "\"mts_eq_level\": ${level}" OR
     NOT config MATCHES "\"mts_eq_auto_recovery\": true" OR
     NOT config MATCHES "\"mts_eq_dual_observation\": true" OR
     NOT manifest MATCHES "\"mts_eq_counters\":" OR
     NOT manifest MATCHES "\"mts_eq_fast_boundary_hits\":" OR
     NOT manifest MATCHES "\"mts_eq_temporal\":" OR
     NOT records MATCHES "worker_wall_interval_ns,worker_thread_cpu_interval_ns")
    message(FATAL_ERROR "MTS level ${level} artifact is incomplete")
  endif()
endforeach()
execute_process(
  COMMAND "${RUNTIME_BASELINE}" invalid 1 1 1 1 1 pcas off 10000000 10000000
    --mts-eq-level l9
  RESULT_VARIABLE invalid OUTPUT_QUIET ERROR_QUIET)
if(invalid EQUAL 0)
  message(FATAL_ERROR "Invalid MTS level was accepted")
endif()
