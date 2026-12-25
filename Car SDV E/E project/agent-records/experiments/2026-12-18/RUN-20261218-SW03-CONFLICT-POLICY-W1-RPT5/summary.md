# SW-03 conflicting-rank policy evidence

## Scope and integrity

This separate bundle curates all 15 conflict-workload runs without changing the earlier mixed or reverse archives. Every source `result.csv` is preserved byte-for-byte under `raw/`. `source_metadata.json` retains independently computed manifest/config/result SHA-256 values, all source-recorded config/result digests, exact non-path argv values, sanitized normalized configs, and source/clock/environment/trace/exit metadata.

All 15 source config and result digests matched recomputation. Source manifests do not contain an external/self hash; independently computed manifest digests are retained. Every run reported `PASS`, exit 0, 360 retained events, complete telemetry/trace collection and zero loss. No run or first repetition was excluded.

Source commit `86dc68edc7e34e3c3e2bfc83a7943c8a496356b0` and clean state are build-time observations, not runtime-tree proof. Executable and bundle-output paths are redacted.

## Policy totals

Each policy contains 450 jobs. Response is `terminal_ns - release_ns`; percentiles use `floor((n-1)*p/100)`. CPU is `worker_thread_cpu_interval_ns`; wall is `handler_wall_ns`. Values are ns.

| Policy | On / late / dropped | Miss | Response p50 / p95 / p99 | Queue HW | CPU p50 / p95 / p99 | Wall p50 / p95 / p99 |
|---|---:|---:|---:|---:|---:|---:|
| FIFO | 299 / 151 / 0 | 151 | 3,669,251 / 6,300,035 / 6,316,268 | 3 | 2,059,488 / 2,066,784 / 2,075,360 | 2,057,497 / 2,074,873 / 2,080,217 |
| Static priority | 300 / 150 / 0 | 150 | 4,114,465 / 6,293,042 / 6,303,170 | 3 | 2,059,520 / 2,066,080 / 2,072,544 | 2,057,497 / 2,070,265 / 2,078,265 |
| EDF | 200 / 250 / 0 | 250 | 3,949,718 / 6,294,579 / 6,311,124 | 3 | 2,059,456 / 2,066,432 / 2,076,192 | 2,057,433 / 2,070,969 / 2,079,993 |

Terminal conservation is 450/450 for each policy. No dropped, expired or unfinished jobs were observed.

## Per-task outcomes and work

| Policy | Task | On / late / drop | Miss | Response p50 / p95 / p99 | CPU p50 | Wall p50 |
|---|---|---:|---:|---:|---:|---:|
| FIFO | A | 150 / 0 / 0 | 0 | 2,141,425 / 2,166,880 / 2,179,353 | 2,061,568 | 2,057,913 |
| FIFO | B | 149 / 1 / 0 | 1 | 4,212,521 / 4,236,082 / 4,267,996 | 2,059,488 | 2,057,497 |
| FIFO | C | 0 / 150 / 0 | 150 | 6,274,116 / 6,311,435 / 6,329,578 | 2,059,392 | 2,057,337 |
| Static priority | A | 150 / 0 / 0 | 0 | 2,145,088 / 5,716,092 / 6,318,635 | 2,061,376 | 2,057,817 |
| Static priority | B | 150 / 0 / 0 | 0 | 4,210,241 / 4,224,321 / 4,232,697 | 2,059,456 | 2,057,528 |
| Static priority | C | 0 / 150 / 0 | 150 | 6,273,945 / 6,296,251 / 6,303,170 | 2,059,424 | 2,057,400 |
| EDF | A | 150 / 0 / 0 | 0 | 2,144,546 / 5,249,390 / 5,973,199 | 2,061,248 | 2,057,752 |
| EDF | B | 47 / 103 / 0 | 103 | 6,009,224 / 6,306,330 / 6,335,028 | 1,885,792 | 1,903,670 |
| EDF | C | 3 / 147 / 0 | 147 | 4,200,025 / 4,235,345 / 4,252,883 | 2,059,424 | 2,057,400 |

These task-level outcome shifts are descriptive side effects of the observed run labels and execution order, not causal attribution. Full CPU/wall p50/p95/p99/max/sums are in `analysis.json`.

## Counterfactual dequeue reconstruction

For every run independently, candidates immediately before an actual dequeue are the not-yet-dequeued rows whose enqueue event precedes that dequeue. All three hypothetical policies operate on that identical set:

- FIFO: minimum `enqueue_order`.
- Static priority: maximum priority, then minimum `enqueue_order`.
- EDF: minimum absolute `deadline_ns`, then minimum `enqueue_order`.

| Actual run label | Backlogged | Pool size 2 | Pool size >=3 | Actual non-FIFO | Three predictions distinct | Observed FIFO / static / EDF / other |
|---|---:|---:|---:|---:|---:|---:|
| FIFO | 158 | 156 | 2 | 0 | 2 | 2 / 0 / 0 / 0 |
| Static priority | 181 | 176 | 5 | 62 | 5 | 0 / 5 / 0 / 0 |
| EDF | 172 | 166 | 6 | 172 | 6 | 0 / 0 / 6 / 0 |

Only 13 backlogged decisions had three distinct predictions; most candidate pools contained exactly two jobs. In all 13 decisive cases the observed job matched the run label's prediction. This is direct event-order evidence for those retained decisions, not a general scheduler ranking.

First retained examples are in `analysis.json`. In each, A/B/C were all candidates: FIFO predicted A (`enqueue_order` first), static priority predicted B (priority 9), and EDF predicted C (earliest deadline). The observed job was A in FIFO, B in static-priority, and C in EDF examples.

## Per-repetition observations

Cells show `on/late/miss/queue-HW/non-FIFO/three-distinct`:

| Condition | R1 | R2 | R3 | R4 | R5 |
|---|---:|---:|---:|---:|---:|
| FIFO | 59/31/31/3/0/2 | 60/30/30/2/0/0 | 60/30/30/2/0/0 | 60/30/30/2/0/0 | 60/30/30/2/0/0 |
| Static priority | 60/30/30/3/24/4 | 60/30/30/2/10/0 | 60/30/30/2/4/0 | 60/30/30/2/20/0 | 60/30/30/3/4/1 |
| EDF | 42/48/48/3/37/3 | 40/50/50/2/33/0 | 44/46/46/3/40/3 | 36/54/54/2/31/0 | 38/52/52/2/31/0 |

All per-run response, CPU/wall and decision counters are retained in `analysis.json`.

## Limits and reproduction

Runs were sequential with deterministic cyclic rotation, not random. `MODE_50W` was one pre-run point query. Clock uncertainty and sustained thermal behavior are unknown. Other users/system work may have been active; CPU affinity does not prove isolation. Trace overhead is included but unquantified. Synthetic loop work is uncalibrated and not hard-real-time evidence. No causal or general policy-ranking claim is supported.

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```

End status: raw integrity, complete traces, terminal conservation, tie behavior tests and same-candidate counterfactual reconstruction pass. Thirteen three-distinct cases were observed and retained; no invalid or trace-loss run exists.
