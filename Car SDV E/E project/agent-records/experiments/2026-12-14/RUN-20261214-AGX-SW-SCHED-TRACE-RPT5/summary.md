# Run RUN-20261214-AGX-SW-SCHED-TRACE-RPT5

- Experiment/task/track and hypothesis: SW-03 / runtime scheduling and instrumentation diagnostic. The measured CPU work might consume most or all of a 1 ms deadline; scheduler and bounded-trace mode differences are descriptive, not assumed improvements.
- Platform/environment/evidence: Jetson AGX Orin Developer Kit; [environment snapshot](../../../environment/ENV-20261214-020543-AGX-ORIN-SW-RUNTIME.md); `MEASURED_SYNTHETIC_CPU_WORKLOAD` software microbenchmark. Worker count was not retained, so configured or observed parallelism cannot be confirmed.
- Source/config: source commit `6baac0727173b0e3387576e26bef30d84d1e376a`; config and its gaps in [config.json](config.json). Exact command arguments, worker count, queue capacity, CPU-loop iteration input, seed, and clean-tree state at execution were not retained.
- Clock/drain: `CLOCK_MONOTONIC` timestamps appear in the CSV. Clock uncertainty and run-local resolution calibration are unknown. The earlier clock diagnostic's reported 1 ns resolution is not an uncertainty bound. Drain settings and instrumentation-loss counters were not retained.
- Conditions: FIFO/tracing off, static priority/tracing off, EDF/tracing off, EDF/tracing on; five repetitions × ten jobs in each condition. Period and relative deadline are both 1,000,000 ns. CPUs 8–11 were selected with `taskset`; MODE_50W was read-only and frequency scaling remained enabled. Run order was fixed, not randomized.
- Reproduction/analysis: source execution followed the `runtime_baseline` interface in [P2 README](../../../../sdv-integration/README.md#current-local-prototype), but exact argv cannot be reconstructed. Re-run the summary with `uv run analyze_trace.py` from this directory. Analysis uses NumPy + Polars, nearest floor-index quantiles `floor((n-1)*p/100)`, and the recorded script is [analyze_trace.py](analyze_trace.py).

## Observed results

Every condition produced 50 rows (five run IDs with ten jobs each); every job was terminal `LATE`. Thus each condition had 0/50 on-time completions and 50/50 deadline misses. Across the four separate conditions: 200 observations, 200 late completions, no other terminal status present in the CSVs. These data establish observed misses for this synthetic configuration, not a general scheduler comparison.

Across all four arms pooled descriptively, response p50/p95/p99/max was 1,070.838 / 1,117.182 / 1,236.496 / 1,268.999 µs; CPU-work p50 was 1,001.799 µs; release-lateness p50 was 55.272 µs. These pooled values mix scheduler and tracing arms and are not a single-config baseline.

| Condition | Response p50 / p95 / p99 / max (µs) | CPU work p50 (µs) | Actual response p50 (µs) | Release lateness p50 (µs) |
|---|---:|---:|---:|---:|
| FIFO, tracing off | 1067.081 / 1099.811 / 1105.219 / 1236.496 | 1001.766 | 1011.462 | 54.863 |
| Static priority, tracing off | 1070.072 / 1105.304 / 1259.751 / 1268.999 | 1001.830 | 1014.214 | 54.898 |
| EDF, tracing off | 1071.151 / 1104.296 / 1119.913 / 1233.558 | 1001.767 | 1013.926 | 55.182 |
| EDF, tracing on | 1077.363 / 1120.703 / 1214.541 / 1215.046 | 1001.863 | 1019.495 | 55.507 |

For EDF, the five paired per-repetition median response deltas (trace on minus off) were +608, +14,122.5, +6,637, -2,492, and +15,649 ns. Their median is +6,637 ns, about +0.62% of the trace-off pooled response median. This is a small descriptive difference from a fixed-order, five-repeat run; it does not establish causal instrumentation overhead or a statistically reliable effect. The trace-on p99 was 94,628 ns higher, while its maximum was lower; tail estimates from only 50 samples are especially unstable.

## Interpretation, limitations, and next experiment

The pooled measured CPU-work median is about 1.80 µs above the configured 1 ms relative deadline, before accounting for release lateness, dispatch, and any other runtime costs. This directly shows that the measured synthetic work itself is near or beyond the deadline budget and is a plausible contributor to the all-late result. It does not isolate the cause because worker count, queueing, loop input, and clock uncertainty were not recorded. Scheduler ranking is therefore inconclusive; no optimizer or performance improvement claim is supported.

Next, retain exact argv and a hashed config, then run randomized/alternated matched scheduler conditions over a calibrated sub-deadline work sweep, with the same worker/queue settings and per-run trace-loss/clock evidence. Keep the 1 ms case as a negative control. Do not tune the deadline after seeing results.

## Artifact integrity

SHA-256 values for the config, analysis script, raw CSV traces, and this summary are recorded in [manifest.json](manifest.json). The raw CSVs remain unchanged.
