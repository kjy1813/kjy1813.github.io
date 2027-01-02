# R-07 controlled repeated campaign

Status: **INVALID_CONTROL_GATES**. Evidence class: measured synthetic CPU/GPU contention on AGX Orin. This is a preserved negative result, not a causal interference result or an optimization baseline.

## Execution and validity

The preregistered campaign completed all eight balanced four-condition blocks serially: 32/32 processes produced retained run evidence. The original finalized `manifest.json` covers 341 artifacts; its hash inventory is preserved unchanged. CPU-only, host-control, and GPU-compute passed their frozen identity, status, configuration, conservation, cadence, and telemetry gates in all eight repetitions.

All eight GPU-memory runs failed the preregistered requirement of zero releases more than one 4 ms period late. Their overrun counts were 11, 5, 13, 3, 13, 12, 10, and 8 by block, for 75 total. Their achieved aggregate release rates remained within the separate ±1% rate tolerance, so average rate did not conceal the lateness gate failure. No invalid run was replaced, no parameter was tuned, and no rerun was performed.

Device execution overlap remains `UNVERIFIABLE_INSTALLED_PROFILER_INCOMPATIBLE`. Installed Nsight Systems 2025.6.3 is preserved as incompatible with CUDA 13.2; a compatible non-installed profiler was excluded. CUDA event durations below are device durations only, not host-aligned absolute intervals. Host slot-lifetime intersections are bookkeeping and do not prove concurrent device execution.

## Descriptive results

Values are the median and range across eight run-level observations. CPU response is each run's p99 `result_delivery_ns - scheduled_release_ns`. GPU-memory is shown only to diagnose the failed gate and is excluded from matched performance inference.

| Condition | Valid runs | CPU response p99 ms | CPU misses / 720 jobs | GPU rate Hz | GPU overruns | CPU-window telemetry samples | Max receipt gap ms | Mean GR3D % |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CPU-only | 8/8 | 3.081 [3.040, 3.279] | 0 | N/A | 0 | 6 [5, 6] | 56.077 [55.598, 56.637] | 0.0 [0.0, 0.0] |
| Host-control | 8/8 | 3.192 [3.054, 3.248] | 0 | 250.004 [250.001, 250.012] | 0 | 5 [5, 6] | 56.110 [55.283, 57.110] | 0.2 [0.0, 0.6] |
| GPU-compute | 8/8 | 3.259 [1.790, 4.936] | 1 | 250.003 [250.001, 250.009] | 0 | 5 [5, 6] | 56.060 [55.656, 57.883] | 5.2 [5.0, 5.8] |
| GPU-memory | 0/8 | 3.230 [1.781, 3.272] | 0 | 250.002 [250.001, 250.010] | 75 total; 10.5 [3, 13] | 5 [5, 6] | 56.048 [55.618, 58.117] | 73.6 [71.0, 75.8] |

The one CPU deadline miss occurred in `b08-p03-gpu-compute`, whose CPU response p99 was 4.936 ms and maximum was 5.561 ms. A CPU miss was not a preregistered run-invalidity gate, so the run remains valid under the frozen protocol; the event is retained and reported rather than excluded.

GPU-compute device-event p99 had a run-level median of 0.322 ms [0.315, 0.363]. Invalid GPU-memory device-event p99 had a median of 10.716 ms [9.181, 12.941], while release-lateness p99 had a median of 9.032 ms [4.677, 10.325]. These device durations and host release-lateness values diagnose why the 4 ms cadence gate was infeasible for the recorded memory condition; they do not prove CPU/device execution overlap.

## Block-paired descriptive differences

Positive values mean the first condition had the larger CPU response p99. No confidence interval, hypothesis test, causal estimate, or ranking is reported because device overlap is unverifiable and the four-condition campaign is invalid.

| Paired difference | Median us | Range us | Positive blocks |
|---|---:|---:|---:|
| Host-control - CPU-only | +39.430 | [-35.168, +146.820] | 6/8 |
| GPU-compute - CPU-only | +126.367 | [-1249.914, +1863.369] | 5/8 |
| GPU-compute - host-control | +40.761 | [-1292.260, +1882.258] | 6/8 |

The compute differences vary in sign and span more than 3 ms across blocks. The evidence therefore does not establish a stable GPU-compute effect on CPU response.

## Disposition

- The campaign is permanently classified `INVALID_CONTROL_GATES`; GPU-memory is not used for matched performance inference.
- CPU-only, host-control, and GPU-compute observations are retained as descriptive partial evidence only.
- No causal GPU-interference, adaptive-control, scheduler-ranking, WCET, hard-real-time, production, or resume-grade improvement claim is supported.
- The concrete blockers are the frozen GPU-memory zero-overrun gate at 250 Hz and unavailable installed tooling for host-aligned device-overlap proof.
- Per-run source values and exact paired vectors are in `postanalysis.json`; original raw data, `analysis.json`, `run-records.json`, preregistration, and finalized manifest remain unchanged.
