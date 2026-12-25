# SW-03 mixed-policy synthetic CPU archive

## Scope and integrity

This bundle curates 30 sequential mixed-task runs (FIFO, static priority and EDF; one and two workers; five repetitions each) plus two calibration runs. It preserves all 32 source `result.csv` files byte-for-byte under `raw/`. `source_metadata.json` retains the independently computed source manifest/config/result SHA-256 values, the config/result values recorded by each source manifest, exact non-path argv values, sanitized normalized configs, source/build observation, clock, environment, trace and exit metadata.

All 32 source config and result digests matched every digest recorded in their source manifests. Source manifests do not carry an external/self digest; their independently computed digests are retained for future identity checks. Every archived CSV digest matches its source result digest. All source runs reported `PASS`, exit 0, complete telemetry/trace collection and zero trace loss.

Source commit `86dc68edc7e34e3c3e2bfc83a7943c8a496356b0` and clean state are CMake build-time observations, not runtime-tree proof. Executable and bundle-output absolute paths are redacted. No private absolute path is stored.

## Mixed-condition results

Values are pooled across 450 jobs per condition. Response is `terminal_ns - release_ns`. Percentiles use `floor((n-1)*p/100)` after ascending sort. CPU is `worker_thread_cpu_interval_ns`; wall is `handler_wall_ns`. All timing values are ns.

| Policy | W | On time / late | Miss | Response p50 / p95 / p99 | Queue HW | CPU p50 / p95 / p99; sum | Wall p50 / p95 / p99; sum |
|---|---:|---:|---:|---:|---:|---:|---:|
| FIFO | 1 | 419 / 31 | 31 | 1,123,950 / 2,791,026 / 5,103,830 | 6 | 485,792 / 626,400 / 688,960; 217,921,024 | 483,527 / 629,161 / 686,954; 217,386,305 |
| FIFO | 2 | 450 / 0 | 0 | 788,799 / 1,474,864 / 1,496,215 | 3 | 675,584 / 696,352 / 705,760; 270,616,672 | 670,762 / 697,162 / 705,098; 269,472,760 |
| Static priority | 1 | 450 / 0 | 0 | 1,151,179 / 1,961,018 / 1,989,396 | 3 | 529,632 / 627,328 / 689,088; 241,322,976 | 530,695 / 629,833 / 687,081; 240,864,404 |
| Static priority | 2 | 450 / 0 | 0 | 768,605 / 1,472,109 / 1,483,523 | 3 | 578,656 / 694,176 / 699,200; 248,505,120 | 583,432 / 695,433 / 703,338; 247,394,484 |
| EDF | 1 | 450 / 0 | 0 | 1,078,439 / 1,961,156 / 1,978,170 | 3 | 523,488 / 626,944 / 689,056; 224,350,752 | 521,896 / 623,881 / 687,050; 223,959,428 |
| EDF | 2 | 450 / 0 | 0 | 784,761 / 1,473,818 / 1,491,031 | 3 | 629,696 / 694,432 / 700,384; 267,448,160 | 629,289 / 697,034 / 703,305; 266,358,121 |

Terminal conservation is 450/450 in every condition. The only misses are 31 late completions in FIFO-W1-R1; no job was dropped, expired or unfinished. Per-run cells below are `on-time/late/miss/queue-high-water`:

| Condition | R1 | R2 | R3 | R4 | R5 |
|---|---:|---:|---:|---:|---:|
| FIFO-W1 | 59/31/31/6 | 90/0/0/2 | 90/0/0/2 | 90/0/0/2 | 90/0/0/3 |
| FIFO-W2 | 90/0/0/3 | 90/0/0/2 | 90/0/0/2 | 90/0/0/2 | 90/0/0/2 |
| Static-priority-W1 | 90/0/0/2 | 90/0/0/3 | 90/0/0/2 | 90/0/0/2 | 90/0/0/2 |
| Static-priority-W2 | 90/0/0/2 | 90/0/0/2 | 90/0/0/2 | 90/0/0/3 | 90/0/0/3 |
| EDF-W1 | 90/0/0/2 | 90/0/0/2 | 90/0/0/3 | 90/0/0/2 | 90/0/0/3 |
| EDF-W2 | 90/0/0/2 | 90/0/0/3 | 90/0/0/2 | 90/0/0/3 | 90/0/0/3 |

## One-millisecond control task

The 1 ms deadline task contributes 150 jobs per condition:

| Policy | W | On time / late | Response p50 / p95 / p99 ns |
|---|---:|---:|---:|
| FIFO | 1 | 139 / 11 | 601,479 / 2,765,237 / 4,760,625 |
| FIFO | 2 | 150 / 0 | 759,539 / 785,008 / 810,340 |
| Static priority | 1 | 150 / 0 | 611,470 / 718,019 / 769,037 |
| Static priority | 2 | 150 / 0 | 676,456 / 778,851 / 792,784 |
| EDF | 1 | 150 / 0 | 592,912 / 716,684 / 767,491 |
| EDF | 2 | 150 / 0 | 723,311 / 783,620 / 795,709 |

## Actual dequeue selection

For each run independently, the analysis orders retained dequeue events. Immediately before each dequeue it reconstructs candidates as rows whose enqueue event has occurred and whose dequeue has not. A backlogged decision has at least two candidates. FIFO predicts the candidate with minimum `enqueue_order`.

| Policy | W | All dequeues | Backlogged decisions | FIFO-compatible | Distinguishable non-FIFO |
|---|---:|---:|---:|---:|---:|
| FIFO | 1 | 450 | 192 | 192 | 0 |
| FIFO | 2 | 450 | 58 | 58 | 0 |
| Static priority | 1 | 450 | 173 | 173 | 0 |
| Static priority | 2 | 450 | 73 | 73 | 0 |
| EDF | 1 | 450 | 172 | 172 | 0 |
| EDF | 2 | 450 | 57 | 57 | 0 |

No non-FIFO decision can be distinguished. This proves only that retained selections were FIFO-compatible under this workload. It does not prove the internal policy, policy equivalence, or a scheduler ranking. Candidate reconstruction depends on complete retained event order; these runs report complete trace collection and zero loss. The workload/order does not provide a successful non-FIFO observation to validate static-priority or EDF selection.

## Factual comparison and limits

The pooled two-worker response p95 is lower than the corresponding one-worker p95 for all three labels. FIFO-W1 alone contains misses, all in R1. These are descriptive facts, not causation or scheduler ranking: runs were sequential and ordered by deterministic cyclic rotation rather than independent randomization; one other busy core was observed as core 1 before and core 7 after; no other benchmark was intentionally started; MODE_50W and tegrastats were point reads only; raw point values are absent from the source bundles; and there is no continuous thermal telemetry. Host interference, thermal evolution and clock uncertainty are therefore unresolved.

Calibration summaries are in `analysis.json`: 10k and 100k each conserve 300/300 completed-on-time jobs, queue high-water 1, and zero misses/loss. Synthetic loop work is not calibrated application work or hard-real-time evidence.

## Reproduction and end status

From this bundle:

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
```

End status: archive integrity and deterministic analysis pass; evidence is descriptive only; scheduler ranking, causal attribution, runtime-tree identity, thermal stability and host isolation are not established.
