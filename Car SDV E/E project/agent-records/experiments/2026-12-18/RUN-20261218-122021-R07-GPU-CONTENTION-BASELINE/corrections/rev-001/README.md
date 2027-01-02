# R-07 overlap correction revision 1

Created 2026-12-18 12:54 KST. This is an append-only, post-hoc reanalysis. It supersedes the original overlap interpretation, not the original bytes. No GPU workload, campaign repetition, installation, or system-setting change occurred.

## Superseded claims

The following original claims are invalid and must not be cited:

- `summary.md` status `VALID_CONTROLS_OVERLAP_PROVEN_NO_CONTENTION_GATE` and its claims of 8/8 GPU-memory and 2/8 GPU-compute execution-overlap repetitions.
- `overlap-analysis.json` fields `proven_kernel_cpu_execution_pairs`, `actual_execution_overlap_proven`, `overlap_proven_repetitions`, and any contention-gate evaluation that treats those fields as valid proof.
- The statement that `worker wall interval - thread CPU time` is a non-running upper bound for `worker_start_ns..work_completion_ns`.

The original files remain unchanged with SHA-256 values recorded in `corrected-analysis.json`. They are retained as the superseded record.

## Root defect

`analyze_overlap.py` ends its CPU wall interval at `work_completion_ns`, but uses `worker_thread_cpu_interval_ns` sampled later at the terminal trace. Runtime source captures `completed_ns` immediately after the handler, then acquires the runtime mutex, records the terminal outcome, and calls `record_trace`. Each trace call samples `CLOCK_MONOTONIC` before `CLOCK_THREAD_CPUTIME_ID`. Consequently, the thread-CPU delta runs from after the start wall timestamp until after the terminal wall timestamp and is not enclosed by either `worker_start_ns..work_completion_ns` or `worker_start_ns..trace_terminal_ns`.

The retained data expose the contradiction: 2,151/2,880 thread-CPU deltas exceed the work-completion wall interval, and 1,167/2,880 exceed even the recorded trace wall interval. The remaining rows are also unusable for this proof because the unrecorded delay from terminal wall sampling to terminal CPU sampling has no retained upper bound. No aligned thread-time lower bound can be established. Actual CPU/GPU execution overlap is therefore **UNPROVEN**, not zero.

## Post-hoc device envelope

The preserved SQLite report has no scheduler/context-switch table. Revision 1 therefore reports only per-launch device-clock envelopes and host launch brackets in `per-launch-bounds.csv`; these do not satisfy or replace the original preregistered definition requiring a kernel interval to intersect a scheduled-on-CPU interval.

For each intervention process, ordered application launches are paired one-to-one with ordered profiler kernels. For launch `i`, profiler API start `a_i` is bracketed by application `submit_start_i..submit_end_i`. Under the explicit post-hoc assumptions that this pairing is correct and the profiler-to-`CLOCK_MONOTONIC` offset is constant during that process:

```text
offset_lower = max_i(submit_start_i - a_i)
offset_upper = min_i(submit_end_i - a_i)
mapped event lower = profiler event + offset_lower
mapped event upper = profiler event + offset_upper
```

All 16 intervention processes have a nonempty common offset interval, 34.593-72.733 us wide. The CSV exposes all 2,560 launch/API/kernel source timestamps, correlation IDs, offset endpoints, mapped API brackets, mapped kernel start/end envelopes, and both profiler and CUDA-event duration observations. It proves only that each mapped API-start interval remains inside its host submit bracket and gives a conservative kernel-placement envelope under the stated assumptions. It does not identify CPU running intervals, prove execution overlap, or establish contention causality.

## Percentile and frozen gates

The response endpoint remains `result_delivery_ns - scheduled_release_ns`. Each run has 90 values, sorted ascending with no exclusions. p99 is the lower order statistic at zero-based index `floor((90 - 1) * 99 / 100) = 88`; there is no interpolation.

The original timing-effect result is unchanged: GPU-compute is positive in 5/8 blocks with median relative p99 difference +1.23%, and GPU-memory is positive in 5/8 with +0.16%. Each misses the frozen requirement of at least 7/8 positive blocks and at least 5% median relative increase. Adaptive eligibility remains **NOT MET**, independently of the overlap correction, and no adaptive run occurred.

## Reproduction

From this directory, using only preserved files:

```sh
python3 test_corrected_overlap.py
python3 analyze_correction.py
python3 test_corrected_overlap.py
sha256sum -c sha256sums.txt
```

Expected results: tests and analysis exit 0; `corrected-analysis.json` reports 340/340 original manifest artifacts with zero mismatches, 2,560 launch bounds, no scheduler tables, and execution overlap `UNPROVEN`; the checksum audit reports every listed file `OK`.

## Remaining gaps

- Exact CPU scheduled intervals are unavailable because scheduler/context-switch records were not retained.
- The terminal thread-CPU sample has no enclosing monotonic endpoint, so no corrected execution-overlap count or positive margin is supportable from these records.
- The post-hoc constant-offset and ordered-pairing assumptions were not preregistered and cannot upgrade the original profiler gate.
- No contention effect, adaptive benefit, scheduler ranking, WCET, hard-real-time, production, or vehicle-safety claim is supported.
