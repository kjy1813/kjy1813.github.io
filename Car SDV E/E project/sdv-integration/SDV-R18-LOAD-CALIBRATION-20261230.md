# SDV R18 load calibration

Status: `PUBLIC SANITIZED`, corrected descriptive Release evidence. R18 is a
synthetic CPU-only, single-process user-space dispatch calibration. It is not a
holdout, production, safety, schedulability, WCET, hard-real-time, ECU, GPU, or
hardware-normalization result.

## Scope and accounting

R18 contains 24 `PASS` runs: two load levels, two policies, and six matched
EDF/fixed-guard pairs per level. Each run offered 210 jobs, for 5,040 offered
jobs and 5,040 unique job identities. `PASS` means the run bundle and accounting
checks reconciled; it does not mean every offered job met its deadline.

Worker offered load is computed as:

`U = sum over the three streams (mean per-task worker THREAD_CPU interval / 6 ms)`

This is offered worker load, not measured whole-system utilization or a CPU
reservation. The schedule-derived window is 422 ms (first scheduled release
through last scheduled release plus one offered period). It is not replaced by
elapsed time.

`active CPU` is the measured process CPU interval divided by the active outer
bracket wall interval. `full-child CPU` is child `RUSAGE` user plus system CPU
divided by child elapsed time, reported as a one-core percentage. These are
different scopes: active CPU is the active bracket measurement, while full-child
CPU includes the complete child lifetime. Neither is a system-wide utilization
claim.

## Per-level and policy calibration

Values are medians across six runs; ranges are minimum..maximum across those
runs. Latencies are milliseconds. `valid n` is the usable latency sample count;
`censor n` is the freshness-censored count excluded from latency percentiles.
P50, p95, and p99 use the floor-index rule. P99 is available for every run here
because each run retained at least 164 usable samples.

| level | policy | worker U | active CPU | full-child CPU | p50 | p95 | p99 | valid n | censor n | queue high-water |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 450k | EDF | 0.785819276 [0.782545676, 0.829837181] | 78.600050% [77.844200%, 83.342400%] | 71.862087% [70.453977%, 75.946451%] | 2.162848 [2.034845, 2.207456] | 3.078285 [3.057388, 3.373041] | 3.711686 [3.525555, 4.328191] | 210 [172, 210] | 0 [0, 38] | 2 [1, 7] |
| 450k | fixed-guard | 0.793315810 [0.788174171, 0.837710019] | 79.782350% [78.958400%, 84.146900%] | 73.031420% [72.073042%, 76.630290%] | 2.603078 [2.528997, 2.612390] | 3.475730 [3.431058, 3.612437] | 3.968698 [3.883832, 4.610083] | 210 [172, 210] | 0 [0, 38] | 2 [2, 7] |
| 470k | EDF | 0.810877638 [0.807244724, 0.820689752] | 81.480900% [80.706900%, 82.202700%] | 73.365869% [71.941078%, 74.562247%] | 2.178256 [2.176863, 2.188928] | 3.291152 [3.036172, 3.529683] | 3.792519 [3.667830, 4.364191] | 210 [209, 210] | 0 [0, 1] | 2 [2, 2] |
| 470k | fixed-guard | 0.811735810 [0.807924724, 0.864087086] | 81.546000% [80.904400%, 86.836100%] | 72.989288% [71.252368%, 77.550201%] | 2.597798 [2.588966, 2.677063] | 3.540452 [3.520179, 4.270270] | 3.958426 [3.824184, 4.818821] | 210 [164, 210] | 0 [0, 46] | 2 [2, 8] |

The 470k fixed-guard maximum active CPU value is 86.836%; the corresponding
worker U maximum is 0.864087086. These are observed calibration values, not a
proof of saturation. R18 does not support a claim of saturation at or above
0.9.

## Outcomes, freshness, queue, and source accounting

- 4,880 `COMPLETED_ON_TIME`, 20 `LATE`, and 140 `EXPIRED_RESULT_FRESHNESS_LIMIT`.
- Deadline misses are all non-`COMPLETED_ON_TIME` outcomes: 160 total.
- 0 dropped, failed, or unknown terminal outcomes.
- Freshness was 4,900 `VALID`, 140 `STALE`, and 0 `UNKNOWN` or `NOT_EVALUATED`.
- Source `MISSED`: 0; source `UNKNOWN`: 0; trace loss: 0.
- Policy `WAIT`: 761 events. Queue high-water is summarized per arm above;
  observed ranges were 1--7 for 450k EDF, 2--7 for 450k fixed-guard, 2--2
  for 470k EDF, and 2--8 for 470k fixed-guard.

Late delivered results remain latency observations. Freshness-censored results
remain in the offered-job and miss denominators but are excluded from the
latency samples. No dropped or unknown row was converted to a successful result.

## Twelve matched fixed-guard minus EDF deltas

Each row is one matched pair. Positive latency means fixed-guard was slower at
that percentile; positive miss/stale deltas mean more fixed-guard outcomes.
`active` is percentage-point delta; `U` is worker-U delta. Latency deltas are
milliseconds.

| level | pair | U | active | p50 | p95 | p99 | miss | stale |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 450k | 1 | -0.039718019 | -4.3840pp | +0.321541 | +0.125025 | -0.372198 | -39 | -38 |
| 450k | 2 | +0.014291276 | +1.6238pp | +0.409510 | +0.540487 | +1.039567 | +15 | +11 |
| 450k | 3 | +0.055164343 | +5.6045pp | +0.568360 | +0.525864 | +0.687882 | +39 | +38 |
| 450k | 4 | +0.004934705 | +1.2476pp | +0.473831 | +0.373670 | +0.277028 | 0 | 0 |
| 450k | 5 | +0.005191543 | +1.4691pp | +0.510152 | +0.370469 | +0.198787 | 0 | 0 |
| 450k | 6 | +0.010146210 | +1.1591pp | +0.406630 | +0.298245 | +0.358277 | 0 | 0 |
| 470k | 1 | -0.000004038 | +0.1743pp | +0.420806 | +0.239779 | +0.241795 | 0 | 0 |
| 470k | 2 | -0.012765029 | -1.2983pp | +0.416935 | +0.183939 | +0.224387 | +7 | +5 |
| 470k | 3 | +0.000776914 | +0.3066pp | +0.408454 | +0.237315 | +0.260036 | 0 | 0 |
| 470k | 4 | +0.004605486 | +0.2953pp | +0.405958 | +0.484007 | +0.018017 | 0 | 0 |
| 470k | 5 | -0.000779200 | -0.0441pp | +0.420711 | +0.254468 | +0.026913 | -1 | 0 |
| 470k | 6 | +0.056842362 | +5.9843pp | +0.499591 | +1.154225 | +1.031055 | +53 | +46 |

The deltas are descriptive matched-pair observations, not significance tests or
causal estimates. Some ranges include both directions; others do not.

## Release context and limitations

R18 is a new developmental Release calibration after R08. R08 included earlier
lower stages and is not directly comparable: workload, levels, seeds, and
build/provenance capture differ. R16 and R17 stopped before workload execution
and are not pooled into R18. The prior R07 Debug result is separate evidence and
is not pooled with this Release calibration.

The initial R18 analysis was flawed because it used per-task U and policy order.
It is superseded by this corrected successor, which uses the sum of mean
per-task worker `THREAD_CPU` intervals over the three streams and actual policy
labels, including reversed execution order. Raw evidence and private run
identifiers are intentionally not reproduced here.

This calibration does not establish absolute hardware guarantees, continuous
CPU isolation, a normalized cross-platform capacity, or a direct saturation
threshold. Active-process CPU may include other process threads; full-child
`RUSAGE` is a separate estimator. A held-out validation run and independently
controlled hardware conditions would be required for stronger release claims.

## Public evidence boundary

This note publishes aggregate values, sanitized load/policy labels, definitions,
and limitations only. It excludes raw traces, private paths, seeds, host IDs,
run IDs, machine identifiers, credentials, and proprietary data. The source
corrected audit independently reconciled 24/24 runs, 120/120 run artifacts, and
100/100 packet checksum entries; those integrity checks do not turn this
developmental calibration into a holdout or saturation guarantee.
