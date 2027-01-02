# SW-03 EDF same-release admission comparison

## Scope and integrity

This bundle archives all ten `result.csv` files from five sequential per-job/same-release-batch pairs as run-named CSVs under `raw/`. The 346,369 archived bytes are byte-identical to their sources. `source_metadata.json` retains the exact non-path arguments, sanitized argv, execution order, source-recorded config/result digests, independently computed source config/result/manifest digests, and execution/build/clock/trace metadata.

All ten source runs reported `PASS`, exit 0, 90 rows, 360 trace events, complete trace collection/telemetry, and zero trace loss. Every source config/result digest matched its manifest, and every archived result digest matched its source. Build-time provenance is clean commit `9b7392fe85c2b8541ed548e34823baaf55dbcfef`, captured at `2026-12-17T21:25:31Z` by CMake configure/build-time Git observation, not runtime-tree observation. The build reports GNU 13.3.0, C++17/Ninja/Release. The executable still present at the common invocation location after collection had SHA-256 `6747778cf608893cc34ccd5033d2fa382120b39437766c4527cd605bf6ec8322`; this is a post-run observation, not attestation of the executed bytes.

The intended intervention is `admission_mode`. Scheduled releases, task graph, seed 42, one worker, queue capacity 128, EDF, trace-on capacity 500, and inherited observed CPU list 8-11 are otherwise matched. Actual enqueue timing and worker wake behavior necessarily differ between modes.

## Outcomes by repetition

Each run conserved all 90 released jobs. Counts below are `C on time / C late`; overlap means B's worker-start event sequence preceded C's enqueue event sequence for the same release sequence. Complete means all A/B/C enqueue event sequences preceded the first A/B/C dequeue event sequence.

| Mode | R1 | R2 | R3 | R4 | R5 | Total C on / late |
|---|---:|---:|---:|---:|---:|---:|
| Per-job | 25 / 5 | 16 / 14 | 20 / 10 | 18 / 12 | 28 / 2 | 107 / 43 |
| Same-release batch | 30 / 0 | 30 / 0 | 30 / 0 | 30 / 0 | 30 / 0 | 150 / 0 |

| Mode | R1 overlap / complete | R2 | R3 | R4 | R5 | Total overlap / complete |
|---|---:|---:|---:|---:|---:|---:|
| Per-job | 5 / 0 | 14 / 10 | 12 / 10 | 13 / 0 | 2 / 0 | 46 / 20 |
| Same-release batch | 0 / 30 | 0 / 30 | 0 / 30 | 0 / 30 | 0 / 30 | 0 / 150 |

All 43 per-job C misses occurred among the 46 observed B-start-before-C-enqueue groups; three such overlaps were on time. The supplied independent nine-miss hypothesis is therefore not the miss count in these ten new runs. Its event-order predicate generalizes to all 43 new C misses, but this association does not prove that the overlap caused a miss.

Across all tasks, per-job recorded 407 on-time and 43 late terminals; same-release batch recorded 450 on-time terminals. A and B were 150/150 on time in each mode. No dropped, expired, unfinished, missing-trace, or telemetry-incomplete row was observed.

## Pooled task latency and queue evidence

Values are ns. Percentiles use sorted index `floor((n-1)*p/100)`. Response is from scheduled release; actual response is from actual release; queue wait is `dequeue_ns - enqueue_ns`. Each row contains 150 jobs.

| Mode | Task | On / late | Response p50 / p95 / p99 | Actual response p50 / p95 | Queue wait p50 / p95 | Release late p50 / p95 |
|---|---|---:|---:|---:|---:|---:|
| Per-job | A | 150 / 0 | 736,201 / 3,188,915 / 3,207,239 | 668,713 / 3,131,274 | 31,392 / 2,505,185 | 60,883 / 79,092 |
| Per-job | B | 150 / 0 | 2,548,631 / 3,040,491 / 3,074,440 | 2,472,481 / 2,928,486 | 1,029,934 / 1,456,179 | 85,648 / 133,745 |
| Per-job | C | 107 / 43 | 1,547,367 / 2,407,525 / 2,429,385 | 1,430,258 / 2,310,559 | 597,768 / 1,454,707 | 104,485 / 178,965 |
| Same-release batch | A | 150 / 0 | 3,003,965 / 3,215,161 / 3,262,711 | 2,943,431 / 3,153,801 | 2,309,663 / 2,513,793 | 60,688 / 76,426 |
| Same-release batch | B | 150 / 0 | 2,379,154 / 2,583,147 / 2,635,535 | 2,313,183 / 2,516,001 | 852,203 / 1,046,798 | 63,696 / 82,593 |
| Same-release batch | C | 150 / 0 | 925,442 / 1,120,920 / 1,147,992 | 859,435 / 1,053,998 | 17,376 / 182,979 | 65,860 / 85,473 |

| Mode | Task | Handler wall p50 / p95 / p99 | Worker CPU p50 / p95 / p99 | Enqueue depth max | Run high-water max |
|---|---|---:|---:|---:|---:|
| Per-job | A | 618,728 / 633,640 / 645,129 | 621,600 / 635,552 / 641,824 | 1 | 3 |
| Per-job | B | 1,441,267 / 1,465,139 / 1,468,051 | 1,443,744 / 1,458,720 / 1,467,776 | 2 | 3 |
| Per-job | C | 824,011 / 845,579 / 849,099 | 826,208 / 837,024 / 846,656 | 3 | 3 |
| Same-release batch | A | 618,312 / 630,312 / 642,440 | 620,384 / 625,536 / 628,128 | 1 | 3 |
| Same-release batch | B | 1,440,915 / 1,462,259 / 1,469,555 | 1,443,136 / 1,450,688 / 1,458,304 | 2 | 3 |
| Same-release batch | C | 824,267 / 840,235 / 852,811 | 827,712 / 842,336 / 919,840 | 3 | 3 |

`analysis.json` retains p50/p95/p99/min/max/sums for every mode, repetition, and task, including response, actual response, release lateness, queue/start wait, handler wall, worker wall/CPU, four queue-depth snapshots, and terminal outcomes.

## Admission interpretation

The complete-group metric is reconstructed solely from retained event sequences. Same-release batch exposed every known A/B/C exact-release group to EDF before any dequeue, and C (2 ms deadline) ran before B (5 ms) and A (8 ms). Per-job dispatch notified the worker after each accepted item, so only 20/150 groups happened to become fully visible before their first dequeue; 46/150 groups instead had B already started before C enqueue.

This is evidence of actual grouping, enqueue, and wake behavior in these runs. It is not evidence that batch mode waits for unknown future arrivals: the implementation groups only the current known jobs sharing the exact scheduled release. It is also not a general EDF, causal latency, or hard-real-time claim. Batch improved C's observed timing while delaying A by the expected EDF order; the comparison therefore describes changed queue visibility and resulting execution order, not free performance improvement.

## Limits and reproduction

The ten runs were sequential and alternated by repetition parity, not randomized. At `2026-12-18 06:26:57 KST`, a single pre-run observation recorded `MODE_50W`, uptime load averages 1.29/1.82/1.50, and two logged-in users. There was no continuous frequency or thermal record, no proof of host isolation, and no quantified clock uncertainty. CPU affinity 8-11 scoped execution but did not exclude other work. Trace timestamps were sampled while holding the runtime mutex; trace overhead is included and unquantified. Build-time source observation is not runtime-tree proof. Result delivery is synchronous handler return, not an independent delivery event. The workload is a deterministic synthetic CPU loop, and observed maxima are not WCET bounds.

```sh
uv run --offline test_analysis_core.py
uv run --offline test_archive.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```
