# SW-03 low/high synthetic CPU sweep

- Source commit: `27b1780a5e1c1b25e4b4fcb490798d4d450b3b6b`; source was clean when the runs were captured.
- Source capture: `2026-12-17T13:15:01Z` (`2026-12-17T22:15:01+09:00` KST), from configure-time git observation rather than a runtime-tree observation.
- Run times: low `13:15:18Z`–`13:15:19Z` (`22:15:18`–`22:15:19` KST); high `13:15:33Z`–`13:15:34Z` (`22:15:33`–`22:15:34` KST). Both source runs reported trace event count 0 and trace loss count 0.
- Evidence class: measured synthetic CPU workload on Ubuntu 24.04.4 LTS, kernel `6.8.12-1021-tegra`, GNU 13.3.0, C++17/Ninja.
- Conditions: one worker, queue capacity 256, FIFO, tracing off, seed 42, five repetitions of 200 jobs, 1 ms period and 1 ms relative deadline. Low uses 1,000 work iterations/job; high uses 100,000.
- Order: fixed and nonrandomized: all low repetitions ran before all high repetitions. This is not a randomized or counterbalanced comparison.
- Power/thermal/clock: `MODE_50W` was a point query only; no power or clock setting was changed. Thermal state and clock uncertainty were unknown.
- CPU-work metric: `cpu_work_ns` is the wall-clock interval recorded around synthetic CPU work, not CPU time.
- Config provenance: `config.json` is the sanitized aggregate config. Original normalized per-run config hashes are low `af74d836f872ac496fe3bc2e5268a24e018da47378e77ce7f1ab5283a7bc4403` and high `d629cfee2902b54dbce67acb8046e0a46297597590974423a2d04708ccb87b05`.

## Observed results

| Condition | Rows | On time | Late | Dropped | Deadline misses |
|---|---:|---:|---:|---:|---:|
| Low (1,000 iterations) | 1,000 | 1,000 | 0 | 0 | 0 |
| High (100,000 iterations) | 1,000 | 0 | 1,000 | 0 | 1,000 |

The two raw CSVs are preserved byte-for-byte as `sw03-low-result.csv` and `sw03-high-result.csv`. Original manifest SHA-256 values and independently verified archived values are recorded in `sha256sums.txt`.

This evidence is descriptive only. It does not establish a scheduler ranking, a causal explanation for the condition difference, or a replication claim. The fixed order, one-worker FIFO configuration, tracing-off mode, unknown thermal/clock uncertainty, and synthetic uncalibrated workload limit interpretation. `PASS` records successful process completion, not a performance improvement.

## Reproduction record

Sanitized exact argv arrays are recorded in `manifest.json`; executable and bundle-output path values are replaced with `[REDACTED_EXECUTABLE]` and `[REDACTED_BUNDLE_OUTPUT]`. The remaining arguments preserve the source invocation order and values.
