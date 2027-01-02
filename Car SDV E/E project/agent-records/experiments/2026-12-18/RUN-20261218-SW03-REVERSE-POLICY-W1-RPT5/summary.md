# SW-03 reverse-order policy evidence

## Scope and integrity

This new bundle curates 15 sequential reverse-declaration-order runs without changing the earlier mixed bundle or historical evidence. All source `result.csv` files are preserved byte-for-byte under `raw/`. `source_metadata.json` retains independently computed source manifest/config/result SHA-256 values, every config/result digest recorded by the source manifests, exact non-path argv values, sanitized normalized configs, and source/clock/environment/trace/exit metadata.

All 15 recorded config and result digests matched recomputation, and all archived CSV hashes match the source bytes. Source manifests have no external/self hash; independently computed manifest digests are retained. Every source run reported `PASS`, exit 0, 300 retained trace events, complete telemetry/trace collection and zero trace loss.

Source commit `86dc68edc7e34e3c3e2bfc83a7943c8a496356b0` and clean state are build-time observations, not runtime-tree proof. Executable and bundle-output paths are redacted; no private absolute path is stored.

## Policy totals

Each policy has 375 jobs. Response is `terminal_ns - release_ns`; percentiles use `floor((n-1)*p/100)` after ascending sort. CPU is `worker_thread_cpu_interval_ns`; wall is `handler_wall_ns`. Timing values are ns.

| Policy | On time / late | Miss | Response p50 / p95 / p99 | Queue HW | CPU p50 / p95 / p99; sum | Wall p50 / p95 / p99; sum |
|---|---:|---:|---:|---:|---:|---:|
| FIFO | 150 / 225 | 225 | 2,091,531 / 3,266,771 / 3,586,873 | 3 | 1,005,856 / 1,119,776 / 1,187,104; 388,661,024 | 1,007,852 / 1,124,879 / 1,185,039; 388,857,419 |
| Static priority | 149 / 226 | 226 | 2,088,985 / 3,264,530 / 3,614,489 | 3 | 1,005,504 / 1,120,928 / 1,191,488; 390,051,584 | 1,007,309 / 1,133,231 / 1,195,183; 390,341,156 |
| EDF | 150 / 225 | 225 | 2,085,712 / 3,291,610 / 3,526,456 | 2 | 1,006,624 / 1,120,256 / 1,186,304; 390,403,040 | 1,009,708 / 1,127,374 / 1,184,975; 390,644,230 |

Terminal conservation is 375/375 for every policy. No job was dropped, expired, unfinished or omitted. Static-priority R4 has one additional late completion; it is retained, not excluded.

## Per-repetition evidence

| Policy | R | On / late | Miss | Queue HW | Response p50 / p95 / p99 ns | Backlogged / non-FIFO |
|---|---:|---:|---:|---:|---:|---:|
| FIFO | 1 | 30 / 45 | 45 | 2 | 2,092,227 / 3,104,740 / 3,196,204 | 34 / 0 |
| FIFO | 2 | 30 / 45 | 45 | 2 | 2,082,796 / 3,253,869 / 3,338,857 | 30 / 0 |
| FIFO | 3 | 30 / 45 | 45 | 2 | 2,090,644 / 3,278,034 / 3,438,275 | 30 / 0 |
| FIFO | 4 | 30 / 45 | 45 | 3 | 2,102,182 / 3,326,650 / 3,518,379 | 33 / 0 |
| FIFO | 5 | 30 / 45 | 45 | 2 | 2,101,307 / 3,433,372 / 3,610,714 | 30 / 0 |
| Static priority | 1 | 30 / 45 | 45 | 2 | 2,082,087 / 3,097,323 / 3,214,216 | 31 / 31 |
| Static priority | 2 | 30 / 45 | 45 | 2 | 2,097,382 / 3,406,023 / 3,601,585 | 31 / 31 |
| Static priority | 3 | 30 / 45 | 45 | 2 | 2,089,241 / 3,264,530 / 3,447,268 | 31 / 31 |
| Static priority | 4 | 29 / 46 | 46 | 3 | 2,098,471 / 3,268,402 / 3,538,892 | 32 / 32 |
| Static priority | 5 | 30 / 45 | 45 | 2 | 2,096,679 / 3,259,986 / 3,614,489 | 30 / 30 |
| EDF | 1 | 30 / 45 | 45 | 2 | 2,080,611 / 3,101,296 / 3,440,579 | 31 / 31 |
| EDF | 2 | 30 / 45 | 45 | 2 | 2,097,607 / 3,267,922 / 3,436,303 | 30 / 30 |
| EDF | 3 | 30 / 45 | 45 | 2 | 2,084,091 / 3,268,946 / 3,470,928 | 30 / 30 |
| EDF | 4 | 30 / 45 | 45 | 2 | 2,093,308 / 3,265,650 / 3,455,920 | 32 / 32 |
| EDF | 5 | 30 / 45 | 45 | 2 | 2,100,807 / 3,270,323 / 3,438,608 | 31 / 31 |

Full per-run CPU/wall distributions and sums are in `analysis.json`.

## Task deadline evidence

| Policy | Task / deadline | On / late | Response p50 / p95 / p99 ns |
|---|---|---:|---:|
| FIFO | logging / 3 ms | 150 / 0 | 1,103,167 / 1,558,365 / 1,709,927 |
| FIFO | perception / 2 ms | 0 / 75 | 2,092,227 / 2,445,354 / 2,453,771 |
| FIFO | control / 1 ms | 0 / 150 | 2,871,126 / 3,437,327 / 3,596,153 |
| Static priority | logging / 3 ms | 144 / 6 | 2,098,222 / 2,880,874 / 3,236,308 |
| Static priority | perception / 2 ms | 5 / 70 | 3,094,108 / 3,614,489 / 3,679,630 |
| Static priority | control / 1 ms | 0 / 150 | 1,886,909 / 2,322,965 / 2,519,147 |
| EDF | logging / 3 ms | 146 / 4 | 2,098,502 / 2,785,045 / 3,240,971 |
| EDF | perception / 2 ms | 4 / 71 | 3,094,470 / 3,470,928 / 3,595,289 |
| EDF | control / 1 ms | 0 / 150 | 1,762,920 / 2,315,701 / 2,453,130 |

## Event-based selection evidence

For each run independently, candidates immediately before each retained dequeue are rows already enqueued and not yet dequeued. A backlogged decision has at least two candidates. FIFO predicts minimum `enqueue_order`; static priority predicts maximum priority with FIFO tie-break; EDF predicts minimum absolute deadline with FIFO tie-break.

| Policy | Dequeues | Backlogged | FIFO-compatible | Distinguishable non-FIFO | Policy-preferred |
|---|---:|---:|---:|---:|---:|
| FIFO | 375 | 157 | 157 | 0 | 157 |
| Static priority | 375 | 155 | 0 | 155 | 155 |
| EDF | 375 | 154 | 0 | 154 | 154 |

Concrete retained-row preconditions are embedded in `analysis.json`:

- Static-priority R1: logging:0 (`enqueue_order=0`, enqueue event 0, priority 1) and perception:0 (`enqueue_order=1`, enqueue event 1, priority 3) were both candidates at dequeue event 2. Perception was selected before the older logging row.
- EDF R1: perception:0 (`enqueue_order=1`, enqueue event 3, 2 ms relative deadline) and control:0 (`enqueue_order=2`, enqueue event 4, 1 ms relative deadline) were both candidates at dequeue event 6. Control was selected before the older perception row.

Thus the retained traces demonstrate actual FIFO divergence for both non-FIFO labels, and FIFO itself remains FIFO-compatible. They do not distinguish static priority from EDF because priority and deadline rankings are aligned in this workload. Policy labels, response differences and task outcomes do not establish scheduler ranking, causation or general performance superiority.

## Limits and reproduction

Runs were sequential with deterministic cyclic rotation, not independent randomization. Clock uncertainty, power mode, temperature/thermal history and other busy cores are unknown. Trace timestamps are sampled under the runtime mutex and their overhead is included but unquantified. The 300,000-iteration loop is uncalibrated synthetic work, not application workload or hard-real-time evidence. No other benchmark was intentionally started, but host isolation was not proven.

From this bundle:

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```

End status: raw integrity, terminal conservation, trace completeness and deterministic event-based analysis pass. Actual non-FIFO choices are demonstrated for static-priority and EDF labels; ranking and causal claims remain unsupported.
