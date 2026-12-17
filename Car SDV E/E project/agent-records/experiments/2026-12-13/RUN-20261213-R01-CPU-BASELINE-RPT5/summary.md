# R-01 CPU-only single-thread baseline, five repetitions

- Source commit: `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`
- Platform: NVIDIA Jetson AGX Orin Developer Kit; aarch64; Linux `6.8.12-1021-tegra`; power mode last read as `MODE_50W` (no clock/power settings changed)
- Scenario: approved six periodic task classes, 200 ms, seed 7, 1,000 deterministic synthetic CPU-loop iterations per job
- Workload: 44 releases per repetition; 220 total; `release_ns` is scheduled absolute monotonic time, with separate observed release and lateness
- Results: 5/5 repetitions completed 44/44 on-time; 0 terminal losses and 0 deadline misses. This is a measured CPU-only single-thread harness baseline, not an integrated SDV runtime or calibrated application-cost result.
- Median of per-run response p50/p95/p99: 85,490 / 131,828 / 140,750 ns. Median per-run max observed response: 159,182 ns.
- Median of per-run release-lateness p50/p95/p99: 71,424 / 123,617 / 129,518 ns. Max observed across runs: 174,799 ns.
- Measured run duration: approximately 200.06 ms; median achieved rate: approximately 219.93 jobs/s.
- Each CSV preserves all 44 rows and the run-specific identifier. Checksums are recorded in `manifest.json`.
- Integrity follow-up (2026-12-13 20:48 KST): an independent `sha256sum baseline-*.csv` check found that the recorded hashes for repetitions 02–05 did not match the committed CSV bytes. The manifest now records the actual hashes and preserves the previous values in `integrity_audit`. This note changed `summary.md`, so its artifact hash was also refreshed; its previous value is retained in the audit metadata. No CSV or measured value was changed or regenerated.
- Limitations: no queue, GPU, service transport or calibrated task cost; no workload instrumentation on/off comparison; background OS load/affinity/thermal drift were not controlled or sampled during each repetition. These results do not establish a product/runtime performance claim.

| Repetition | Response p50 / p95 / p99 / max (ns) | Release-lateness p50 / p95 / p99 / max (ns) | Jobs/s | Deadline misses |
|---|---|---|---:|---:|
| 01 | 85,490 / 129,410 / 157,256 / 159,182 | 74,066 / 123,617 / 147,950 / 148,072 | 219.936 | 0/44 |
| 02 | 87,547 / 135,205 / 140,750 / 163,439 | 73,358 / 124,312 / 129,518 / 152,238 | 219.924 | 0/44 |
| 03 | 87,016 / 131,828 / 135,482 / 151,375 | 74,337 / 121,273 / 122,563 / 140,174 | 219.929 | 0/44 |
| 04 | 82,530 / 120,354 / 131,458 / 137,071 | 69,533 / 114,530 / 125,666 / 125,903 | 219.934 | 0/44 |
| 05 | 84,483 / 155,235 / 165,193 / 185,967 | 71,424 / 144,739 / 156,329 / 174,799 | 219.932 | 0/44 |

The table reports each repetition separately; pXX values are not pooled across runs.

Across all 220 event rows, pooled response p50/p95/p99/max observed is 85,721/136,910/159,183/185,967 ns; pooled release-lateness p50/p95/p99/max observed is 73,283/125,710/148,072/174,799 ns. The manifest records the pooled values and percentile rule.
