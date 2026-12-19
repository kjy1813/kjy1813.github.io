# Sanitized command record

All workload conditions are serial. `${GPU_BINARY}`, `${TELEMETRY_SCRIPT}`, `${RUN_DIR}`, `${NSYS}`, `${LOCAL_PROFILE_DIR}`, `${CPU_BINARY}`, and `${BUILD_DIR}` are reviewer-selected local paths; no private absolute path is published.

```bash
bash "${RUN_DIR}/run-initial-gpu.sh" "${GPU_BINARY}" "${TELEMETRY_SCRIPT}" "${RUN_DIR}"

timeout --signal=TERM --kill-after=2s 10s "${GPU_BINARY}" MODE 12 20000 1 16 WORK_PARAMETER

"${NSYS}" profile --trace=cuda --sample=none --cpuctxsw=none --export=sqlite \
  --output="${LOCAL_PROFILE_DIR}/CONDITION" \
  "${GPU_BINARY}" MODE 12 20000 1 16 SELECTED_WORK_PARAMETER

/usr/bin/g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic \
  "${RUN_DIR}/cpu_load_control.cpp" -o "${BUILD_DIR}/cpu_load_control"

taskset -c SELECTED_CPU timeout --signal=TERM --kill-after=2s 10s \
  "${CPU_BINARY}" matched-host-control 12 20000 16 12000
taskset -c SELECTED_CPU timeout --signal=TERM --kill-after=2s 10s \
  "${CPU_BINARY}" cpu-compute 12 20000 16 12000
taskset -c SELECTED_CPU timeout --signal=TERM --kill-after=2s 10s \
  "${CPU_BINARY}" cpu-memory 12 20000 16 12000
```

The actual per-attempt labels, modes, parameters, elapsed times, and exits are retained in `raw/*-meta.txt`. Failed attempts are retained and never replaced.
