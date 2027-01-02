# Run RUN-20261219-031200-R07-LOAD-CALIBRATION

- Task/track: R-07 exploratory GPU load calibration and limited CPU workload controls.
- Platform/evidence: Jetson AGX Orin, measured synthetic microloads, MODE_50W unchanged.
- Source: base `5402a9d54224c952b10cb1b99a61f0e4667fad9c`, pre-existing dirty worktree disclosed.
- Status: `EXPLORATORY_COMPLETE_PARTIAL_TARGET_COVERAGE`.
- Claim boundary: device kernel interval union only. CPU-on-CPU overlap, CPU/GPU overlap, causal interference, physical DRAM bytes, clock alignment, profiler overhead, thermal stability, and hard-real-time behavior are not established.

## Frozen method and execution count

`preregistration.json` was written and JSON-validated before the first workload. The fixed GPU period remained 20 ms (50 Hz), with 12 operations, one stream, and two 16 MiB CUDA allocations per attempt. Initial compute parameters were 14,336/43,008/86,016/129,024 iterations and memory parameters were 4/12/24/36 passes for 10/30/60/90% targets. The frozen rule allowed one adjustment only when profiler-off median CUDA-event busy was outside target +/-5 percentage points. Only both 90% levels adjusted, to compute 250,836 and memory 69; every first attempt remains in `raw/`.

Execution was serial: 11 profiler-off CUDA-harness processes including one no-kernel host control, eight selected profiler-on processes, and three CPU processes. Each workload condition had its own 50 ms `tegrastats` collector, followed by a one-second cooldown. No other benchmark was intentionally launched. The existing desktop, service, container, and OS background activity was not isolated.

The profiler-on value merges all CUDA kernel half-open intervals `[start,end)` for one condition and divides that device union by the fixed 12 x 20 ms nominal duration. Kernel-start deltas are calculated only within the profiler timeline. No profiler-to-host clock offset is assumed. Profiler-off CUDA event values are reported separately and are not substituted for profiler intervals.

## GPU observations

| Mode | Target | Selected work | Event median off | Kernel union on | Kernel-start delta median | Kernels >20 ms | Submit median off | Logical bytes/kernel | Logical bytes/condition |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| compute | 10% | 14,336 | 9.283% | 9.266% | 19.993 ms | 0/12 | 38.8 us | 33,554,432 | 402,653,184 |
| memory | 10% | 4 | 10.256% | 10.230% | 19.992 ms | 0/12 | 69.8 us | 134,217,728 | 1,610,612,736 |
| compute | 30% | 43,008 | 27.769% | 27.647% | 19.989 ms | 0/12 | 41.9 us | 33,554,432 | 402,653,184 |
| memory | 30% | 12 | 30.527% | 30.401% | 20.005 ms | 0/12 | 46.4 us | 402,653,184 | 4,831,838,208 |
| compute | 60% | 86,016 | 55.429% | 46.270% | 19.997 ms | 0/12 | 77.8 us | 33,554,432 | 402,653,184 |
| memory | 60% | 24 | 60.010% | 45.404% | 19.996 ms | 0/12 | 41.2 us | 805,306,368 | 9,663,676,416 |
| compute | 90% | 250,836 | 60.951% | 69.718% | 19.998 ms | 1/12 | 34.7 us | 33,554,432 | 402,653,184 |
| memory | 90% | 69 | 73.758% | 78.171% | 19.997 ms | 1/12 | 46.6 us | 2,315,255,808 | 27,783,069,696 |

The no-kernel CUDA host control had 12 rows, zero kernel duration, 28.3 us median submit interval, 77.5 us maximum release lateness, and 554.4 ms process elapsed including CUDA initialization and teardown. All profiler-off selected attempts had zero release lateness above one 20 ms period. The adjusted 90% profiler-on conditions each contained one kernel longer than the 20 ms budget and did not reach 90%; they are retained as `NOT_ACHIEVED_WITHIN_ONE_PREREGISTERED_ADJUSTMENT` rather than tuned again. The 60% profiler-on unions were only about 45-46% despite profiler-off event medians near 55-60%, demonstrating instability across these single observations rather than a calibrated universal mapping.

Profiler-on command elapsed was 2.88-2.94 s versus 0.55-0.58 s profiler-off, but the former includes Nsight startup, capture processing, SQLite export, and different executions. This fixed-order single observation is only an instrumentation-mode distinction, not an overhead estimate.

Logical bytes are source-level reads plus writes: compute counts one logical 16 MiB read and write per kernel, while memory counts `2 * 16 MiB * passes`. They are not measured physical DRAM traffic and exclude cache, write-allocation, prefetch, and implementation effects.

## CPU observations

| Condition | Thread CPU median | Work wall median | Release lateness p95 | Units total | Logical bytes total | Deadline overruns |
|---|---:|---:|---:|---:|---:|---:|
| matched host control | 0.023 ms | 12.700 ms | 0.077 ms | 0 | 0 | 0/12 |
| CPU compute | 11.927 ms | 11.952 ms | 0.077 ms | 26,771,456 dependent FP operations | 192 | 0/12 |
| CPU memory | 12.506 ms | 12.540 ms | 2.268 ms | 64 full 16 MiB sweeps | 2,147,483,648 | 0/12 |

All three used one executable, CPU 11, a 16 MiB allocation, 12 absolute 20 ms releases, a 12 ms active-or-sleep window, the same timing calls, and the same CSV schema. The host control sleeps and therefore does not match active instructions, cache traffic, bandwidth, or scheduler demand. It is a timing/allocation control, not an activity-matched causal control. The conditions ran independently and provide no CPU-on-CPU overlap evidence.

## Safety, telemetry, raw evidence, and limits

Frozen stops were 80 C, 8 GiB available memory, 10 s per condition, CUDA/telemetry failure, and period-budget rules. None fired. Across retained telemetry, maximum parsed temperature was 49.562 C. Available memory was 61,018,710,016 bytes before and 61,285,527,552 bytes after; swap use remained zero. MODE_50W was unchanged. These short observations do not establish sustained thermal or clock stability, and `tegrastats` is not process-attributed.

Public compact raw evidence is under `raw/`: 114 files and 283,388 bytes, including sanitized CSV, stderr, telemetry streams, condition metadata, safety point samples, and the expected malformed CPU CLI failure (`64`). No workload failure was replaced. Verification found local paths in eight original Nsight console streams and the malformed CLI usage stream; those nine original byte streams were preserved as additional local-only artifacts before sanitized public copies were written. The 25 local-only profiler/console files total 3,697,510 bytes because profiler metadata may contain private paths and host/process details; sizes and SHA-256 values are retained in `manifest.json` and `gpu-analysis.json`.

Reproduction commands use placeholders in `commands.md`. Key derived evidence is `gpu-analysis.json` and `cpu-analysis.json`; `analyze_calibration.py` deterministically recomputes the GPU interval unions from read-only SQLite and preserved CSV evidence. Nsight process-tree scheduling is intentionally not requested or used in this calibration, so the known scheduler-data blocker is neither retested nor bypassed.
