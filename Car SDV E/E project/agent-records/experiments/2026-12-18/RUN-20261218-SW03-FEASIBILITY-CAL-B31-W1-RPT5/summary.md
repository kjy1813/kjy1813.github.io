# SW-03 calibrated feasibility policy evidence (B31)

## Scope and integrity

This new bundle archives the 3 calibration and 15 feasibility `result.csv` files as 18 run-named CSVs under `raw/`. The 691,420 raw bytes are byte-identical to their sources. `source_metadata.json` retains exact sanitized argv/config values, source-recorded config/result digests, independently computed source config/result/manifest digests, and execution/source/clock/trace metadata. Source manifests have no external self-hash; their recorded values are explicitly labeled computed metadata hashes.

All source config/result digests matched their manifests, all archived CSV digests matched the source results, and all 18 source manifests reported `PASS`, exit 0, complete trace collection/telemetry, and zero trace loss. The single computed runtime binary digest is `690217a5ff51b41cadb49355ca387a621fc7f9c661a3532d9d00e76c4b187a6f`. Build-time provenance is clean commit `b31de0ccb74731c9e94302a967d18303876b0ff3`, GNU 13.3.0, C++17/Ninja/Release.

## Calibration

Targets are ideal 10 ms task-model inputs, not measured costs. Pooled distributions contain all 150 observations per task. Values are ns; percentiles use sorted index `floor((n-1)*p/100)`.

| Task | Iterations | Target | Wall p50 / p95 / p99 | CPU p50 / p95 / p99 | Wall p50 - target |
|---|---:|---:|---:|---:|---:|
| A | 90,000 | 600,000 | 619,178 / 634,346 / 647,978 | 623,232 / 633,696 / 638,432 | +19,178 (+3.20%) |
| B | 210,000 | 1,400,000 | 1,446,038 / 1,467,863 / 1,472,599 | 1,452,928 / 1,461,216 / 1,470,720 | +46,038 (+3.29%) |
| C | 120,000 | 800,000 | 828,493 / 830,829 / 833,581 | 835,648 / 840,672 / 854,528 | +28,493 (+3.56%) |

| Task | R1 wall p50/p95 | R2 wall p50/p95 | R3 wall p50/p95 |
|---|---:|---:|---:|
| A | 618,474 / 623,817 | 622,665 / 623,914 | 619,658 / 646,922 |
| B | 1,446,166 / 1,447,255 | 1,440,951 / 1,461,174 | 1,446,455 / 1,471,191 |
| C | 829,933 / 830,861 | 824,845 / 830,701 | 824,749 / 829,741 |

Calibration did not make the target values measured facts. It selected iteration counts whose pooled wall p50 values were 3.20-3.56% above those target inputs in this run context.

## Feasibility outcomes

Each policy has 450 conserved jobs. Response is `terminal_ns - release_ns`; actual response is from actual release. No dropped, expired, unfinished, missing-trace, or telemetry-incomplete row was observed.

| Policy | On time / late | Miss | Response p50 / p95 / p99 | CPU p50 / p95 / p99 | Wall p50 / p95 / p99 |
|---|---:|---:|---:|---:|---:|
| FIFO | 337 / 113 | 113 | 1,772,305 / 3,005,406 / 3,170,940 | 707,072 / 1,444,480 / 1,448,256 | 710,347 / 1,442,742 / 1,454,486 |
| Static priority | 322 / 128 | 128 | 2,148,084 / 3,015,671 / 3,191,102 | 825,792 / 1,451,040 / 1,457,248 | 823,788 / 1,452,054 / 1,460,023 |
| EDF | 441 / 9 | 9 | 1,537,616 / 3,002,679 / 3,162,439 | 826,080 / 1,445,376 / 1,454,816 | 824,013 / 1,452,375 / 1,459,734 |

EDF did not achieve the ideal overhead-free all-on-time prediction: 9 measured jobs were late. These totals are descriptive observations from sequential, cyclically ordered runs and do not establish a causal policy ranking.

## Per-task pooled distributions

| Policy | Task | On / late | Miss | Response p50 / p95 | Actual response p50 / p95 | CPU p50 / p95 | Wall p50 / p95 |
|---|---|---:|---:|---:|---:|---:|---:|
| FIFO | A | 150 / 0 | 0 | 704,528 / 729,795 | 643,306 / 659,690 | 622,112 / 629,696 | 618,601 / 629,162 |
| FIFO | B | 150 / 0 | 0 | 2,156,561 / 2,180,187 | 2,060,736 / 2,091,873 | 1,442,752 / 1,446,176 | 1,440,759 / 1,452,855 |
| FIFO | C | 37 / 113 | 113 | 2,990,417 / 3,023,124 | 2,865,709 / 2,909,549 | 825,888 / 831,776 | 823,853 / 838,189 |
| Static priority | A | 150 / 0 | 0 | 704,539 / 3,184,647 | 642,858 / 3,126,961 | 622,048 / 627,456 | 618,697 / 628,810 |
| Static priority | B | 150 / 0 | 0 | 2,148,361 / 2,173,931 | 2,057,088 / 2,086,017 | 1,442,784 / 1,456,384 | 1,440,790 / 1,458,807 |
| Static priority | C | 22 / 128 | 128 | 2,979,200 / 3,010,628 | 2,860,429 / 2,899,725 | 825,888 / 834,368 | 823,853 / 837,549 |
| EDF | A | 150 / 0 | 0 | 704,125 / 3,002,679 | 644,394 / 2,943,310 | 623,680 / 626,976 | 618,762 / 626,089 |
| EDF | B | 150 / 0 | 0 | 2,985,293 / 3,015,455 | 2,905,709 / 2,926,861 | 1,442,848 / 1,451,328 | 1,440,791 / 1,459,095 |
| EDF | C | 141 / 9 | 9 | 1,535,983 / 2,003,382 | 1,432,406 / 1,913,406 | 826,112 / 832,544 | 824,045 / 839,565 |

All per-policy/repetition/task p50/p95/p99/min/max/sums, including release lateness, are retained in `analysis.json`.

## Actual dequeue reconstruction

For each source run independently, the candidate set immediately before an actual dequeue is every not-yet-dequeued row with a smaller enqueue event sequence. All three predictions use that same observed set: FIFO minimum enqueue order; static priority maximum numeric priority then enqueue order; EDF minimum absolute deadline then enqueue order.

| Run label | Backlogged | Two candidates | A/B/C all pending | Three predictions distinct | Actual FIFO / static / EDF / other in distinct cases |
|---|---:|---:|---:|---:|---:|
| FIFO | 167 | 159 | 8 | 8 | 8 / 0 / 0 / 0 |
| Static priority | 178 | 157 | 21 | 21 | 0 / 21 / 0 / 0 |
| EDF | 174 | 164 | 10 | 10 | 0 / 0 / 10 / 0 |

Only 39 of 1,350 actual dequeues had A, B, and C simultaneously pending and three distinct predictions. In those 39 retained decisions the selected job matched the source run label. This is direct evidence for those event states only; it does not justify assuming all three were pending at other releases or a general performance ranking.

## Repetition-level drift and outcomes

Cells are `on/late/miss; backlogged/triple`; release lateness p50/p95 follows in ns.

| Policy | R1 | R2 | R3 | R4 | R5 |
|---|---|---|---|---|---|
| FIFO | 80/10/10; 36/4; 78,409/182,447 | 70/20/20; 36/3; 78,241/114,137 | 63/27/27; 30/0; 97,781/146,324 | 62/28/28; 32/1; 79,042/120,126 | 62/28/28; 33/0; 89,928/151,706 |
| Static priority | 62/28/28; 46/15; 77,074/124,758 | 71/19/19; 31/0; 77,850/116,402 | 63/27/27; 33/0; 88,452/140,778 | 63/27/27; 31/0; 78,914/138,644 | 63/27/27; 37/6; 77,038/106,643 |
| EDF | 89/1/1; 33/1; 76,009/104,296 | 88/2/2; 39/6; 77,211/108,958 | 89/1/1; 34/0; 78,345/118,511 | 88/2/2; 33/0; 77,299/105,630 | 87/3/3; 35/3; 81,216/141,740 |

Raw work distributions drift materially in some early FIFO/static repetitions. For example, task B wall p50 ranges 708,363-1,440,854 ns across FIFO repetitions and 1,202,610-1,447,894 ns across static-priority repetitions, while EDF spans only 1,440,727-1,440,950 ns. Task-level spans for CPU and wall are explicitly reported in `analysis.json`; no cause is assigned.

## Limits and reproduction

Runs were sequential with deterministic cyclic rotation, not randomization. `MODE_50W` was one pre-run point query. Clock uncertainty, continuous clocks, sustained thermal state, and host isolation are unknown. `taskset -c 8-11` scoped affinity but did not exclude other work. Trace overhead is included and unquantified. The synthetic loop is not application work or hard-real-time evidence. No causal ranking is claimed.

```sh
uv run --offline test_analysis_core.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```
