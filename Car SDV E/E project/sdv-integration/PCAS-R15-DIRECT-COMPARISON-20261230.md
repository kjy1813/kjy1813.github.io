# PCAS R15 direct comparison

Status: `PUBLIC SANITIZED`, descriptive developmental evidence only. R15 is a
synthetic, CPU-only, single-process user-space dispatch comparison. It is not a
holdout and does not establish causality, statistical significance, superiority,
novelty, feasibility, WCET, schedulability, safety, production readiness, ECU or
GPU behavior, or a hard-real-time guarantee.

R15 measured the earlier PCAS prototype. Subsequent development revised its WAIT
counterfactual timeline and added a shared prediction-step budget; the numbers
below are not measurements of that revised implementation.

## Question and policy pairs

This note directly compares PCAS with three matched policies:

- `fixed-guard`: cost-independent guarded baseline;
- `release-EDF`: release-aware EDF baseline; and
- `cost-slack`: release-aware cost-slack baseline.

There were 144 `PASS` runs, 34,560 offered jobs, and 72 matched policy pairs.
Each comparison row below summarizes six matched manifest pairs. The four
strata are low-stagger-35k, calibrated-moderate-240k, collision-240k, and
mixed-cost-35-140-240k.

## Delta convention and units

Every delta is **baseline minus PCAS**. Latency deltas are in nanoseconds (ns):

- positive latency delta: PCAS had lower observed latency in that percentile;
- negative latency delta: PCAS had higher observed latency;
- zero: equal at the reported precision.

Miss deltas are in jobs, using the same baseline-minus-PCAS order:

- positive miss delta: PCAS had fewer deadline misses;
- negative miss delta: PCAS had more deadline misses.

Each cell is `median [minimum, maximum]` across the six matched-pair deltas.
P50, p95, and p99 are floor-index descriptive percentiles. P99 was computed
only when a run had at least 100 usable latency observations. The per-run
offered-job count was 240; usable latency observations ranged from 225 to 240
when freshness censoring occurred. Late delivered results remain latency
observations; freshness-censored results do not.

## All twelve comparisons

| Baseline | Stratum | p50 delta (ns) | p95 delta (ns) | p99 delta (ns) | miss delta (jobs) |
|---|---|---:|---:|---:|---:|
| fixed-guard | low-stagger-35k | -3,040.5 [-6,465, 1,408] | -5,920.5 [-184,963, 127,137] | 3,120.0 [-84,801, 121,121] | 0.0 [0, 0] |
| fixed-guard | calibrated-moderate-240k | -82,960.5 [-467,687, 521,511] | 483,142.5 [478,599, 492,840] | 435,382.0 [323,268, 478,471] | 0.0 [0, 0] |
| fixed-guard | collision-240k | -3,104.0 [-179,331, 54,913] | -104,225.5 [-336,324, 199,267] | -47,729.0 [-356,229, 336,421] | -7.0 [-76, 23] |
| fixed-guard | mixed-cost-35-140-240k | 2,224.5 [-10,656, 8,225] | -10,096.0 [-177,058, 165,378] | -61,649.0 [-143,586, 99,074] | 0.0 [0, 0] |
| release-EDF | low-stagger-35k | 1,631.5 [-7,616, 6,944] | -7,264.5 [-159,394, 166,883] | -62,193.0 [-129,985, 84,898] | 0.0 [0, 0] |
| release-EDF | calibrated-moderate-240k | -3,407.0 [-275,172, 99,266] | -79,681.0 [-439,622, 145,570] | -315,173.0 [-458,086, 22,145] | 0.0 [0, 0] |
| release-EDF | collision-240k | -1,952.5 [-95,392, 58,529] | -5,247.5 [-152,642, 179,107] | -75,889.5 [-241,155, 198,820] | -6.5 [-24, 35] |
| release-EDF | mixed-cost-35-140-240k | 543.5 [-4,832, 3,328] | -26,928.0 [-73,185, 5,281] | 2,304.0 [-1,623,959, 35,329] | 0.0 [-3, 0] |
| cost-slack | low-stagger-35k | -943.5 [-73,857, 3,361] | 82,241.5 [-10,304, 170,305] | 36,992.5 [10,112, 149,986] | 0.0 [0, 0] |
| cost-slack | calibrated-moderate-240k | 86,529.0 [-219,203, 954,509] | -6,960.0 [-459,942, 211,811] | -229,571.5 [-566,025, 194,210] | 0.0 [-2, 0] |
| cost-slack | collision-240k | -2,496.5 [-270,660, 166,370] | 3,280.0 [-78,369, 74,818] | 109,697.5 [-66,177, 147,970] | -5.5 [-33, 26] |
| cost-slack | mixed-cost-35-140-240k | 528.0 [-7,360, 5,920] | -8,288.0 [-35,456, 5,760] | -20,912.5 [-94,530, 23,008] | 0.0 [0, 0] |

## Descriptive comparison summary

Across the 72 p99 pair comparisons, PCAS was lower/faster in 36 and higher/slower
in 36 under the delta convention above. By baseline, the p99 lower/higher counts
were fixed-guard 13/11, release-EDF 8/16, and cost-slack 15/9. These are counts
of pairwise observations, not statistical tests.

PCAS had fewer misses in 8 matched pairs and more misses in 12; the remaining
matched pairs had zero miss delta. The broad ranges in the table include both
directions in several strata. This is a mixed descriptive result, not evidence
of a general PCAS benefit or disadvantage.

## Outcomes, freshness, and retained failures

The terminal outcome totals were:

- 32,692 `COMPLETED_ON_TIME`;
- 1,793 `LATE`; and
- 75 `EXPIRED_RESULT_FRESHNESS_LIMIT`.

The deadline-miss definition includes every terminal state other than
`COMPLETED_ON_TIME`, so the total was 1,868 misses. Freshness totals were 34,485
`VALID`, 75 `STALE`, 0 `UNKNOWN`, and 0 `NOT_EVALUATED`. No unknown or
not-evaluated category was converted to zero, and no trace loss was reported.

There were 313 policy `WAIT` events and 66 `MISSED` source events. Source misses
are a separate generated-source accounting dimension, not additional deadline
misses. Latency censoring was explicit and retained in the denominator notes
above.

## CPU and decision-accounting scope

R15 recorded active-process CPU time against active outer-bracket wall time and
also recorded child user/system CPU (`RUSAGE`) separately. These are different
scopes and are not interchangeable. This direct-comparison note does not turn
either into a system-wide CPU-utilization or isolation claim; it publishes no
unreported aggregate CPU delta.

The PCAS decision records contain 17,280 job-level actions across the 72 PCAS
runs: `EDF_FAST_PATH` 15,847, `FORCED_DEFER` 1,431, and `FALLBACK_EDF` 2.
The separate 313 `WAIT` events are retained as policy telemetry and are not
silently folded into those action totals. These counts describe observed
decisions; they do not establish decision-time overhead or causal contribution.

## Relationship to R14 and earlier rounds

The R14 fixed-guard WAIT intervention is a separate control comparison, not an
interpretation of this R15 PCAS-versus-baseline result. R14 explicitly separated
that intervention from the PCAS no-wait ablation and reported no causal or
general significance claim. See
[PCAS-R14-DEVELOPMENT-RESULT-20261230.md](PCAS-R14-DEVELOPMENT-RESULT-20261230.md).

R15 follows R14 development and is not holdout evidence. R13 was partial: its
sequence stopped after 16 valid paired manifests because of an identity
mismatch, with a later `UNKNOWN` and `UNATTEMPTED` state retained. R13 is not
pooled into these R15 counts. No external attestation was available for these
development packets; internal checksum and packet checks are integrity evidence,
not independent attestation.

## Prior-art boundary

The R08 calibration note records the prior-art boundary and links the primary
works; this comparison does not claim originality. See
[PCAS-R08-CALIBRATION-20261230.md](PCAS-R08-CALIBRATION-20261230.md), including
the linked works by Ekelin, Nasri and Fohler, Zhao et al., Dechter, Shaw, and
Mladenovic and Hansen.

Primary links carried forward from R08:

- Ekelin, *Clairvoyant Non-Preemptive EDF Scheduling*, [IEEE DOI](https://doi.org/10.1109/ecrts.2006.7).
- Nasri and Fohler, *Non-work-conserving Non-preemptive Scheduling*, [IEEE DOI](https://doi.org/10.1109/ecrts.2016.11).
- Zhao et al., *Real-Time Scheduling with Predictions*, [IEEE Xplore](https://ieeexplore.ieee.org/document/9984790) and [DOI](https://doi.org/10.1109/rtss55097.2022.00036).
- Dechter, *Enhancement schemes for constraint processing*, [Elsevier DOI](https://doi.org/10.1016/0004-3702(90)90046-3).
- Shaw, *Using Constraint Programming and Local Search Methods to Solve Vehicle Routing Problems*, [Springer DOI](https://doi.org/10.1007/3-540-49481-2_30).
- Mladenovic and Hansen, *Variable neighborhood search*, [Elsevier DOI](https://doi.org/10.1016/S0305-0548(97)00031-2).

## Privacy and evidence basis

This public note retains aggregate values, sanitized policy/stratum labels, and
method definitions only. It excludes host paths, private seeds, run identities,
machine identifiers, raw traces, and secrets. The evidence basis is the completed
independent R15 descriptive audit: 12 manifest groups, 144 `PASS` runs, 72
matched pairs, 34,560 offered jobs, 12/12 manifest identities passing, 720/720
declared run artifacts passing, and 142/142 packet checksum entries passing.
These integrity counts do not change the descriptive and limited-sample
interpretation above.
