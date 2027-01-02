# RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE

Status: `PASS_WITH_LIMITATIONS` / local `NOT_SYNCED`. This is a measured synthetic CPU-only AGX study, not application, WCET, feasibility, causal-ranking, or hard-real-time evidence.

## Design and provenance

- Five requested methods: EDF per-job admission, EDF same-release batch admission, fixed-guard, release-EDF, and cost-slack. Every process used one worker and CPU affinity 8-11. The four batch methods shared exact-release batch admission; per-job EDF is separate because queue exposure differs.
- Five randomized-base, balanced cyclic main blocks covered practical 1 ms and 15 ms C phase offsets. Three rotated ablation blocks covered fixed guard 0/1 ms, release jitter 0/1 ms, and calibrated estimate multipliers 0.8/1.2. Five alternating trace-off/on pairs used batch EDF only.
- The synthetic fixture is deliberately scaled. No ideal 0.1 ms result is claimed. The earlier `RUN-20261219-143500...` is preserved but excluded as a causal baseline because costs were policy-confounded and decision timing was absent.
- Isolated calibration completed before comparison: 50 handler samples per task. Frozen p95 estimates were A/B/C 1,288,562 / 5,792,432 / 3,343,790 ns. These are empirical configured estimates, not exact execution costs or bounds.
- The exact forecast claim is limited to prevalidated generated identity, release, deadline, cost field, and forecast-index matching. Fixed-guard used no costs. CLI prevalidation accepted fixed-guard with lookahead 20 ms/guard 0.5 ms and rejected lookahead 0.499999 ms/guard 0.5 ms with exit 2.
- Source was dirty at build-time base `0bad49614b86197daba022400a5369d055d2a747`. The complete relevant source subset is frozen in `source-snapshot.tar.gz`; binary SHA-256 is `bb64d664c8859babe3bb4bbfec4222749b9f238a2615e662a434f47172021805`.

## Main actual outcomes

Each row contains five processes and 150 jobs. Every condition conserved 150 unique jobs as 150 `COMPLETED_ON_TIME`; deadline misses, drops, expiry, unfinished work, trace loss, decision loss, and decision clock-unavailable counts were all zero.

| Method / C phase | A response p99 ns | B response p99 ns | C response p99 ns | Queue-delay p99 ns | All-decision p99 ns | Makespan p50 ns | Completed jobs/s p50 |
|---|---:|---:|---:|---:|---:|---:|---:|
| per-job EDF / 1 ms | 11,968,909 | 11,946,532 | 8,471,082 | 9,375,969 | 1,120 | 911,852,532 | 32.900 |
| batch EDF / 1 ms | 11,961,709 | 6,152,664 | 8,471,718 | 9,363,361 | 1,216 | 911,698,098 | 32.906 |
| fixed-guard / 1 ms | 11,952,493 | 6,135,229 | 8,463,714 | 9,368,321 | 62,945 | 911,744,049 | 32.904 |
| release-EDF / 1 ms | 11,934,947 | 6,135,091 | 8,454,273 | 9,377,186 | 70,433 | 905,949,892 | 33.114 |
| cost-slack / 1 ms | 12,105,231 | 6,277,978 | 8,601,060 | 9,365,441 | 58,817 | 911,754,642 | 32.904 |
| per-job EDF / 15 ms | 8,662,079 | 8,507,572 | 3,600,657 | 6,053,779 | 1,184 | 918,451,984 | 32.664 |
| batch EDF / 15 ms | 8,814,940 | 6,314,238 | 3,578,679 | 6,060,371 | 1,184 | 918,397,070 | 32.666 |
| fixed-guard / 15 ms | 8,682,591 | 6,162,124 | 3,662,420 | 6,065,907 | 45,697 | 918,394,926 | 32.666 |
| release-EDF / 15 ms | 8,684,567 | 6,210,060 | 3,605,683 | 6,101,524 | 64,929 | 918,450,798 | 32.664 |
| cost-slack / 15 ms | 8,692,727 | 6,192,664 | 3,707,653 | 6,117,621 | 49,184 | 916,786,713 | 32.723 |

Main batch worker orders were identical across policy labels: `BCA` for all 50 early groups and `BAC` for all 50 late groups. Per-job EDF exposed partial queues and mixed early `ACB` 27/50 versus `BCA` 23/50, and late `ABC` 16/50 versus `BAC` 34/50. Therefore zero misses and close latency values are not policy equivalence, while this particular main fixture also did not activate bounded defer.

## Ablations and telemetry

- All ten ablation conditions conserved 90/90 on-time jobs with zero misses. Jitter 0/1 ms and estimate 0.8/1.2 did not change terminal counts. Their C response p99 range was 8,477,757-8,645,988 ns; this is a negative terminal-count result, not equivalence.
- Fixed guard 0 ms retained `BCA` and no wait. Fixed guard 1 ms retained 30 `NOTIFIED_OR_SPURIOUS` waits totaling 25,833,477 ns, maximum 974,509 ns, changed all 30 group orders to `CBA`, and still had zero misses. Its C response p99 was 3,487,900 ns, queue-delay p99 10,201,357 ns, and decision p99 51,809 ns.
- Every retained `decisions.csv` row was analyzed: 2,730 events total across calibration, main, ablations, and trace-on controls. Trace-off deliberately retained only the decisions header, so decision duration, queue delay, queue high-water, and stage intervals are null there, not zero.
- Queue/block is enqueue-to-post-removal dequeue. The threshold-free starvation proxy is its observed maximum; main maxima were 6,086,100 to 9,579,556 ns depending on condition, with no terminal starvation evidence. No starvation threshold was preregistered, so no binary starvation count is claimed.
- General idle duration is unavailable: no-ready condition-variable idle lacks a retained start boundary. Only policy-requested defer waits are measured. Post-decision-to-start, per-task responses, handler wall, makespan, throughput, and frozen-estimate error remain in `analysis.json`.
- Main median estimate errors varied by policy despite frozen estimates: A approximately -0.085 to +0.793 ms, B -2.959 to -0.787 ms, and C -1.714 to -0.053 ms. The estimate is therefore not exact actual cost and must not be treated as one.
- Trace-on minus trace-off paired task-C response-median deltas were +32.287, +50.440, +165.662, +126.740, and +47.399 us; median +50.440 us. All signs were positive, but five alternating pairs without independent thermal/frequency isolation do not establish causal tracing overhead.

## Integrity, timestamps, and limits

- Actual executions: 3 calibration + 50 main + 30 ablation + 10 trace-control = 93 bundles; 93/93 manifest status `PASS`; 2,850/2,850 configured rows and unique identities; every terminal count conserved; every config/result/decisions artifact hash matched its manifest.
- `raw-sha256.txt` inventories all raw bundles and logs. `analysis.json` SHA-256 is `ee4414d72f5183ad2e7cddc5a2411baea5172501dc999a1192d959182773e2f0`; raw inventory SHA-256 is `714954943d5ac433650a2e504bc8b9de05864bf9814d2479d03bf96ef671be7d`.
- Pre/post power mode was `MODE_50W`; no GPU workload, other benchmark, install, privilege, power/clock setting, commit, or push was launched. The runtime-specific process guard was clear before and after, but it does not prove whole-host isolation. Continuous thermal/frequency state and clock uncertainty remain unknown.
- Manifest wall timestamps have one-second resolution: 7/93 bundles have equal start/end strings. Duration and latency use retained monotonic nanoseconds; equal wall strings are flagged and never interpreted as zero duration.
- Five main and three ablation repeats are descriptive and too small for defensible inferential confidence intervals. No CI or percent improvement claim is reported. Observed maxima are not worst-case bounds.
- One order-extraction helper initially failed with an `AttributeError` after the immutable analysis had passed; a corrected read-only command produced the recorded order counts. Two preflight commands also failed before workload launch due to an incorrect local CTest root and one nonexistent snapshot path; corrected commands passed and the failures are disclosed rather than erased.

## Reproduction

```sh
bash run_calibration.sh
bash run_study.sh
python3 test_analyze.py
python3 analyze.py > analysis.reproduced.json
cmp analysis.json analysis.reproduced.json
sha256sum -c raw-sha256.txt
```

Raw bundle paths contain local absolute argv/output paths and remain `NOT_SYNCED` pending sanitation and independent review.
