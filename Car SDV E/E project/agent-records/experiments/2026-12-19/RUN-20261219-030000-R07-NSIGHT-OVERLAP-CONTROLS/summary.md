# Run RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS

- Experiment/task/track: R-07 / SW-03 bounded Nsight scheduling control.
- Hypothesis: a direct process-tree capture can retain CUDA kernels, NVTX ranges, and actual CPU scheduled intervals without installation or security-setting changes.
- Platform/evidence class: Jetson AGX Orin / measured synthetic CPU-GPU profiler control.
- Source state: branch `sdv/SW-03-runtime`, base `5402a9d54224c952b10cb1b99a61f0e4667fad9c`, pre-existing dirty worktree disclosed.
- Toolchain: CUDA 13.2 NVCC V13.2.86, C++17, `sm_87`; Nsight Systems 2026.3.1.157.
- Status: **FAIL**. CUDA/NVTX collection succeeded, but the required CPU scheduler data was absent.

## Design and acceptance rule

One bounded process contained both controls. The negative phase synchronized its GPU kernel before a 50 ms CPU busy interval. The positive phase launched the same kernel asynchronously before a 50 ms CPU busy interval. The run would establish the control only if the exported trace contained nonempty actual CPU scheduling intervals in addition to the CUDA kernels and NVTX ranges. NVTX wall-time ranges or application-reported core IDs were not accepted as scheduler evidence.

Exactly one intended unprofiled execution and one profiled execution were performed, in that fixed order. No benchmark ran in parallel, no repetition was added after observing the result, and no package, kernel/security, power, or clock setting was changed.

## Sanitized reproduction

The retained command stream did not include a verbatim compile transcript. The following equivalent commands reproduce the published source and recorded profiler options; `${NSYS}`, `${RUN_DIR}`, and `${BUILD_DIR}` are reviewer-selected local paths.

```bash
/usr/local/cuda-13.2/bin/nvcc -std=c++17 -arch=sm_87 -Xcompiler=-Wall,-Wextra,-Werror \
  "${RUN_DIR}/nsight_overlap_control.cu" -o "${BUILD_DIR}/nsight_overlap_control"
"${BUILD_DIR}/nsight_overlap_control"
"${NSYS}" profile --trace=cuda,nvtx,osrt --cuda-trace-scope=process-tree \
  --sample=none --cpuctxsw=process-tree --export=sqlite \
  --output="${BUILD_DIR}/profiled" "${BUILD_DIR}/nsight_overlap_control"
```

The actual source passed strict NVCC compilation before execution. Both workload invocations exited 0 and returned `sample=32.0001`.

## Observed evidence

The SQLite export contains 2 CUDA kernel rows, 4 NVTX rows, 15 CUDA runtime rows, 1,954 OS runtime rows, 45 profiler-overhead rows, and 24 diagnostic rows. It contains no `SCHED_EVENTS` table.

The negative kernel ended at capture-relative 298,794,075 ns. The negative CPU NVTX range began 46,690 ns later, so the recorded host annotation and kernel do not overlap. The positive kernel occupied 349,716,751-363,144,261 ns and is fully contained by the positive NVTX range, 348,911,717-398,969,421 ns. This confirms the intended host-side control construction and GPU timing only. It does **not** prove that CPU instructions were scheduled while the positive kernel executed.

The trace records these exact diagnostics:

> Unable to configure the collection of CPU IP/backtrace samples, context switch data, or event sampling data. Try the 'nsys status --environment' command to learn more.

> Scheduling information is absent. The thread activity is deduced based on OS runtime libraries traces. This is inaccurate and does not take into account asynchronous interrupts and exception faults.

This occurred even though `nsys status -e` reported `perf_event_open` and process-tree CPU profiling as `OK`; system-wide profiling reported `Fail`, root privilege was disabled, and the observed paranoid level was 2. The run therefore preserves a collection blocker rather than silently escalating privileges or changing settings.

Application-reported elapsed values were 330,228,839 ns unprofiled and 305,939,133 ns profiled. This single fixed-order pair is descriptive only and cannot estimate profiler overhead; the profiled value being lower reinforces that no causal overhead claim is defensible.

## Decision and limitations

- Actual CPU/GPU execution overlap remains **UNPROVEN** because no CPU scheduled interval exists in the export.
- No epsilon, lower bound, migration classification, or scheduler-overlap count was inferred from NVTX, OS runtime calls, thread CPU deltas, or sampled core IDs.
- The raw `.nsys-rep`, SQLite export, binary, and console logs remain local-only. Their hashes are recorded in `manifest.json`; private paths, user/host identifiers, and raw profiler metadata are not published.
- The next protocol must first establish an allowed collection path that produces nonempty scheduler rows. System-wide/root collection or security-setting changes require separate owner approval and were outside this run.

See `capture-analysis.json` for compact extracted intervals, row counts, diagnostics, and the explicit classification.
