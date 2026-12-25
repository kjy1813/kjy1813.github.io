# R-07 GPU contention baseline

Status: **VALID_CONTROLS_OVERLAP_PROVEN_NO_CONTENTION_GATE**. Evidence class: profiled measured synthetic CPU/GPU workload on AGX Orin. Adaptive prerequisite: **NOT MET**.

## Execution and validity

The preregistered eight balanced blocks completed 32/32 serial runs under the extracted, non-installed Nsight Systems 2026.3.1 CLI. All processes exited as expected, all run validation lists are empty, and MODE_50W was unchanged before and after. The run retained 2,880 CPU job rows and 1,280 GPU rows for each of host-control, GPU-compute, and GPU-memory.

Every GPU row emitted the fixed 20 ms period. All 24 GPU-bearing runs achieved 50 Hz within one percent and had zero releases more than one period late. This resolves the prior campaign's cadence blocker without altering its artifacts or validity classification. The original new-campaign manifest covers 340 artifacts; all 340 hashes were recomputed with zero mismatches before append-only profiler analysis files were added.

## Actual simultaneous execution evidence

The profiler raw report contains 2,560 kernels: 1,280 compute and 1,280 memory, exactly 160 for each of eight repetitions. Host-control produced no kernel records. CUDA launch records were correlated to each kernel by process and correlation ID.

Nsight did not export CPU scheduler/context-switch tables despite the requested process-tree mode. The analysis therefore did not equate process coexistence, stream in-flight state, host submit/sync intervals, CUDA event durations, or utilization with overlap. Instead, each process's 160 launch API timestamps were bounded against the application's `CLOCK_MONOTONIC` submit intervals, producing one common profiler-to-monotonic offset interval per process (width 34.593-72.733 us). A kernel/worker intersection counts only when its minimum intersection under both offset endpoints exceeds the worker interval's complete non-running upper bound (`worker wall interval - thread CPU time`). This proves some actual CPU execution occurred while the GPU kernel was executing even without scheduler interval locations.

Under that conservative rule, simultaneous actual GPU-kernel/CPU execution is proven in 8/8 GPU-memory repetitions, with 28-45 proven kernel/job pairs per run. It is proven in only 2/8 GPU-compute repetitions; the short approximately 0.286 ms kernels and fixed phase did not intersect CPU execution in the other six. Exact per-run PIDs, kernel counts, offset widths, pair counts, and limits are in `overlap-analysis.json`.

## Metric-preserving comparison

CPU response p99 remains `result_delivery_ns - scheduled_release_ns` over the same 90-job graph. Values below are run-level median and range across eight blocks. Profiling overhead is present in every condition but may be condition-dependent.

| Condition | Valid runs | CPU response p99 ms | CPU misses / 720 jobs | GPU rate Hz | GPU overruns | GPU event p99 ms | Median mean GR3D % |
|---|---:|---:|---:|---:|---:|---:|---:|
| CPU-only | 8/8 | 3.153 [3.038, 4.150] | 1 | N/A | 0 | N/A | 0.0 |
| Host-control | 8/8 | 3.193 [1.791, 3.309] | 0 | 50.00005 | 0 | 0.002 | 3.4 |
| GPU-compute | 8/8 | 3.125 [3.087, 3.397] | 0 | 50.00005 | 0 | 0.286 | 4.8 |
| GPU-memory | 8/8 | 3.211 [3.088, 3.312] | 0 | 50.00003 | 0 | 8.294 | 39.6 |

The one CPU-only miss occurred in `b03-p03-cpu-only` (p99 4.150 ms, maximum 4.563 ms). CPU misses were endpoints, not run-invalidity gates, so it is retained.

| Paired difference vs host-control | Median p99 difference | Median relative difference | Positive blocks | Actual-overlap repetitions | Frozen contention gate |
|---|---:|---:|---:|---:|---:|
| GPU-compute | +37.351 us | +1.23% | 5/8 | 2/8 | FAIL |
| GPU-memory | +5.151 us | +0.16% | 5/8 | 8/8 | FAIL |

Both arms fail the preregistered requirement of at least 7/8 positive paired blocks and at least 5% median relative p99 increase. Block 6 is a retained outlier for both GPU arms relative to its unusually low host-control p99; it is not excluded. The evidence establishes repeatable memory-workload execution overlap, but it does not establish a consistent CPU timing degradation attributable to that overlap.

## Disposition and limits

- The adaptive prerequisite is not met, so no adaptive run was executed.
- The GPU-memory arm is a valid 50 Hz interference baseline with actual overlap evidence and a negative contention result under this CPU graph.
- GPU-compute does not meet the 8/8 overlap gate at this fixed phase and cannot support a contention conclusion.
- `overlap-analysis.json` is reproducible from the preserved SQLite report and application CSVs with `uv run --offline analyze_overlap.py`.
- This is bounded synthetic evidence, not a scheduler ranking, WCET, hard-real-time, production, vehicle-safety, or adaptive-benefit claim.
