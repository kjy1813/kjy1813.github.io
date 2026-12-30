# PCAS R19 revised result

Status: **PUBLIC SANITIZED**. This is a descriptive report of the revised
R19 synthetic dispatch packet and its independent numerical audit. It is not a
causal, statistical-significance, novelty, safety, schedulability, WCET,
production-readiness, ECU, GPU, or hard-real-time claim.

## Executive result and policy direction

The revised PCAS implementation was measured against EDF, fixed-guard,
release-EDF, and cost-slack in five workload strata. The matched p99 and miss
results are mixed: the six-pair ranges cross zero in most rows, and no global
PCAS improvement is established. The practical direction is therefore to keep
PCAS as an experimental policy candidate, not to replace EDF or the stronger
baselines. Any next comparison should preserve the revised timeline and shared
prediction-budget implementation, predeclare the quantile convention, and
isolate host scheduling before making an improvement claim.

## Packet and accounting

- 60 manifests, 720 runs, 360 matched pairs, and 168,480 offered jobs.
- Artifact hashes matched 3,600/3,600. Manifest/evidence and offered-count
  reconciliation mismatches were zero.
- Terminal totals: 160,542 `COMPLETED_ON_TIME`, 6,953 `LATE`, and 985
  `EXPIRED_RESULT_FRESHNESS_LIMIT`.
- Deadline misses are `offered - COMPLETED_ON_TIME`: 7,938. The 6,953 late
  results are not the complete miss count because 985 freshness-expired results
  also missed the deadline.
- Freshness totals: 167,495 `VALID`, 985 `STALE`, 0 `UNKNOWN`, and 0
  `NOT_EVALUATED`.
- Generated source jobs: 1,024,833; source `MISSED`: 303; trace loss: 0.
  Source misses are a separate source-generation dimension, not additional
  deadline misses.

## Delta convention and censoring

Every comparison below is **right minus left**, exactly as named in the table.
Latency deltas are nanoseconds (ns); miss deltas are jobs.

- Positive p99 means the right policy had a higher p99 latency than the left.
- Negative p99 means the right policy had a lower p99 latency.
- Positive miss delta means more misses for the right policy.
- Each cell is `median [minimum, maximum]` over six matched pair deltas.
- `n=6` is the number of matched pairs for every row.
- Latency rows use completed-on-time and late results only. Freshness-stale
  rows are censored, not converted to zero. Per-run latency observations were
  240 in calibrated-moderate, low-stagger, and mixed-cost; 224--240 in
  collision; and 169--210 in near-candidate. The p99 requirement was at least
  100 observations.
- Primary p99 uses `min(n-1, floor(q*n))`; `floor(q*(n-1))` is a sensitivity
  emitted in the private analysis. R19's preregistration did not resolve this
  `n` versus `n-1` ambiguity, so no exact-convention claim is made here.

## EDF to PCAS: five strata

| Comparison (right minus left) | Stratum | p99 delta (ns) | Miss delta (jobs) | n / censoring |
|---|---|---:|---:|---|
| EDF -> PCAS | calibrated-moderate-240k | +145,889.5 [-467,398, +322,788] | 0 [0, 0] | 6 / 0 stale per run |
| EDF -> PCAS | collision-240k | -18,576.5 [-344,868, +68,608] | +3 [-24, +20] | 6 / 0--16 stale per run |
| EDF -> PCAS | low-stagger-35k | +22,400 [-87,362, +144,994] | 0 [0, +1] | 6 / 0 |
| EDF -> PCAS | mixed-cost-35-140-240k | +18,992.5 [-124,162, +42,561] | 0 [0, 0] | 6 / 0 |
| EDF -> PCAS | near-candidate-450k | +219,777.5 [-817,289, +560,037] | +0.5 [-39, +2] | 6 / 0--41 stale per run |

## PCAS to direct baselines: 15 strata rows

| Comparison (right minus left) | Stratum | p99 delta (ns) | Miss delta (jobs) | n / censoring |
|---|---|---:|---:|---|
| PCAS -> fixed-guard | calibrated-moderate-240k | +460,181.5 [+11,328, +2,429,085] | 0 [-3, 0] | 6 / 0 stale per run |
| PCAS -> fixed-guard | collision-240k | -3,680 [-355,492, +115,361] | +8 [-9, +40] | 6 / 0--16 |
| PCAS -> fixed-guard | low-stagger-35k | -11,728.5 [-103,682, +135,650] | 0 [0, 0] | 6 / 0 |
| PCAS -> fixed-guard | mixed-cost-35-140-240k | -6,929 [-135,362, +41,632] | 0 [-1, 0] | 6 / 0 |
| PCAS -> fixed-guard | near-candidate-450k | +161,938 [-238,754, +354,405] | 0 [-39, +1] | 6 / 0--41 |
| PCAS -> release-EDF | calibrated-moderate-240k | +101,169.5 [-150,467, +276,995] | 0 [0, 0] | 6 / 0 |
| PCAS -> release-EDF | collision-240k | -4,785 [-78,881, +121,698] | -6 [-22, +7] | 6 / 0--16 |
| PCAS -> release-EDF | low-stagger-35k | +98,033 [-58,849, +140,098] | 0 [0, 0] | 6 / 0 |
| PCAS -> release-EDF | mixed-cost-35-140-240k | +7,504 [-86,914, +72,769] | 0 [0, 0] | 6 / 0 |
| PCAS -> release-EDF | near-candidate-450k | +446,693.5 [-34,496, +593,959] | +1 [0, +40] | 6 / 0--41 |
| PCAS -> cost-slack | calibrated-moderate-240k | +55,984.5 [-20,992, +186,339] | 0 [0, 0] | 6 / 0 |
| PCAS -> cost-slack | collision-240k | -38,225 [-360,068, +138,209] | -5.5 [-21, +20] | 6 / 0--16 |
| PCAS -> cost-slack | low-stagger-35k | +92,049 [-125,730, +153,155] | 0 [0, 0] | 6 / 0 |
| PCAS -> cost-slack | mixed-cost-35-140-240k | -26,816.5 [-110,114, +16,992] | 0 [0, 0] | 6 / 0 |
| PCAS -> cost-slack | near-candidate-450k | +150,801.5 [-14,145, +549,736] | 0 [0, +41] | 6 / 0--41 |

These are matched descriptive ranges, not hypothesis tests. A positive or
negative median in one row is not a general policy result.

## Fixed-guard WAIT intervention

This is a targeted paired intervention: the left arm is observed fixed-guard
baseline and the right arm is fixed-guard with WAIT disabled. It is not a
general causal estimate because host scheduling and the fixed schedule were not
isolated and no inferential test was predeclared. `PCAS WAIT0` below is a
separate observation: PCAS emitted no WAIT events in this packet; it must not be
confused with the fixed-guard intervention.

| Stratum | Baseline WAIT | Suppression actions | Intervention WAIT | Baseline no-ready | Intervention no-ready | p99 delta ns (median [min,max]) | Miss delta jobs (median [min,max]) | Identified |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| calibrated-moderate-240k | 394 | 347 | 0 | 498 | 494 | -485,926 [-539,334, -387,332] | 0 [0, 0] | yes |
| collision-240k | 0 | 0 | 0 | 486 | 486 | -139,617.5 [-304,964, +93,761] | +8.5 [-33, +15] | no |
| low-stagger-35k | 0 | 2 | 0 | 1,446 | 1,445 | -64,977.5 [-126,882, +55,936] | 0 [0, 0] | yes |
| mixed-cost-35-140-240k | 2 | 0 | 0 | 1,281 | 1,313 | -63,089 [-393,252, +46,240] | 0 [0, 0] | no |
| near-candidate-450k | 389 | 406 | 0 | 403 | 416 | -245,555 [-1,023,053, +107,265] | 0 [-32, +1] | yes |

The `Identified` label means suppression actions were observed under the
predefined audit rule. It does not mean a causal effect was identified. The
low-baseline WAIT0/suppressed2 and moderate394/347 counts are intentionally
different from other scheduler-state counts in the packet.

## Ablations and activation

The four PCAS ablation outcomes are reported as activation/accounting states,
not as isolated contribution estimates:

| Ablation | Observed activation/accounting | Interpretation |
|---|---|---|
| No WAIT | PCAS WAIT count was 0 in the packet | PCAS WAIT was not a triggered mechanism here; no WAIT contribution is identified. |
| No alternative | No alternative action or explicit `ALTERNATIVE_DISABLED` marker was observed in the audited branch | The no-alternative branch was not triggered; no counterfactual effect is proven. |
| No counterfactual | `COUNTERFACTUAL_DISABLED` markers were observed in the disabled branch | This records disabled counterfactual behavior, not a causal contribution. |
| No risk gate | Direct no-risk-gate comparison rows were present | The rows describe the altered policy arm; they do not isolate a global risk-gate contribution. |

### Numeric ablation deltas

The following are the four ablation comparisons that were previously only
described qualitatively. Every value is **right minus left**, where left is
PCAS and right is the named ablation. Each row is six matched pair deltas;
latency is p99 in ns and misses are jobs. `Activation` is an accounting label,
not proof that the component caused the delta. The censoring ranges shown are
stratum-wide envelopes, not the exact observed range for each comparison.

| Ablation (right minus PCAS) | Stratum | p99 delta (ns) | Miss delta (jobs) | n / censoring | Activation |
|---|---|---:|---:|---|---|
| PCAS -> no-wait | calibrated-moderate-240k | -121,441 [-1,613,459, +206,018] | 0 [0, 0] | 6 / 0 stale per run | PCAS WAIT=0; ablation WAIT=0 |
| PCAS -> no-wait | collision-240k | +7,088 [-172,451, +148,449] | -1.5 [-23, +23] | 6 / 0--16 stale per run | PCAS WAIT=0; ablation WAIT=0 |
| PCAS -> no-wait | low-stagger-35k | -95,937.5 [-175,778, +16,193] | 0 [0, 0] | 6 / 0 | PCAS WAIT=0; ablation WAIT=0 |
| PCAS -> no-wait | mixed-cost-35-140-240k | +10,160.5 [-27,200, +192,706] | 0 [0, 0] | 6 / 0 | PCAS WAIT=0; ablation WAIT=0 |
| PCAS -> no-wait | near-candidate-450k | +94,305.5 [-721,673, +1,163,565] | 0 [-40, +3] | 6 / 0--41 | PCAS WAIT=0; ablation WAIT=0 |
| PCAS -> no-alternative | calibrated-moderate-240k | +196,546 [-8,225, +474,054] | 0 [0, 0] | 6 / 0 | `ALTERNATIVE` action/marker=0 |
| PCAS -> no-alternative | collision-240k | -52,832 [-241,859, +250,851] | +4 [-54, +14] | 6 / 0--16 | `ALTERNATIVE` action/marker=0 |
| PCAS -> no-alternative | low-stagger-35k | +7,232 [-114,561, +119,393] | 0 [0, 0] | 6 / 0 | `ALTERNATIVE` action/marker=0 |
| PCAS -> no-alternative | mixed-cost-35-140-240k | -18,319.5 [-76,769, +144,514] | 0 [0, 0] | 6 / 0 | `ALTERNATIVE` action/marker=0 |
| PCAS -> no-alternative | near-candidate-450k | -189,250.5 [-775,785, +180,737] | 0 [-40, 0] | 6 / 0--41 | `ALTERNATIVE` action/marker=0 |
| PCAS -> no-counterfactual | calibrated-moderate-240k | -67,040.5 [-563,270, +639,687] | 0 [0, 0] | 6 / 0 | `COUNTERFACTUAL_DISABLED`=1,440 |
| PCAS -> no-counterfactual | collision-240k | -70,817.5 [-217,667, +149,762] | -2 [-5, +16] | 6 / 0--16 | `COUNTERFACTUAL_DISABLED`=1,440 |
| PCAS -> no-counterfactual | low-stagger-35k | -79,744.5 [-144,578, +21,184] | 0 [0, 0] | 6 / 0 | `COUNTERFACTUAL_DISABLED`=1,440 |
| PCAS -> no-counterfactual | mixed-cost-35-140-240k | -55,857 [-112,962, -4,320] | 0 [0, 0] | 6 / 0 | `COUNTERFACTUAL_DISABLED`=1,440 |
| PCAS -> no-counterfactual | near-candidate-450k | -200,386.5 [-1,077,965, +1,041,036] | 0 [-27, +10] | 6 / 0--41 | `COUNTERFACTUAL_DISABLED`=1,260 |
| PCAS -> no-risk-gate | calibrated-moderate-240k | -59,649.5 [-124,129, +168,642] | 0 [0, 0] | 6 / 0 | no-risk-gate arm observed |
| PCAS -> no-risk-gate | collision-240k | +16,112 [-296,580, +97,313] | +16 [-34, +31] | 6 / 0--16 | no-risk-gate arm observed |
| PCAS -> no-risk-gate | low-stagger-35k | -43,856 [-150,369, +227,650] | 0 [0, +2] | 6 / 0 | no-risk-gate arm observed |
| PCAS -> no-risk-gate | mixed-cost-35-140-240k | +24,736 [-20,032, +69,793] | 0 [0, 0] | 6 / 0 | no-risk-gate arm observed |
| PCAS -> no-risk-gate | near-candidate-450k | +48,609 [-88,800, +773,994] | 0 [-38, 0] | 6 / 0--41 | no-risk-gate arm observed |

No ablation row is a component contribution estimate. In particular, the
no-counterfactual rows contain an explicit disabled marker, and the
no-alternative rows have zero alternative activation; neither state proves a
counterfactual effect or a no-effect result.

Positive findings are limited to packet integrity, zero trace loss, explicit
freshness accounting, and the fact that the configured prediction budget was
not exceeded. Adverse or non-supporting findings are the mixed p99/miss ranges,
the 985 stale results, 303 source misses, no identified PCAS WAIT mechanism,
and the lack of a global performance improvement. The ablation packet does not
identify which PCAS component caused an outcome.

## CPU and worker-U accounting

The packet reports separate CPU scopes. `active CPU %` is active process CPU
time divided by the active outer-bracket wall time. `full CPU %` is child user
plus system `RUSAGE` CPU divided by runner elapsed time. These are not
interchangeable and neither is system-wide utilization. Worker `U` is the sum
of per-task mean worker CPU interval divided by that task's offered period;
the JSON also retains worker wall-U separately. The following is the actual
PCAS arm, summarized across its 48 runs per stratum as median [minimum,
maximum]. Percentages are percent; U is dimensionless.

| Stratum | Active CPU % | Full CPU % | Worker CPU U |
|---|---:|---:|---:|
| calibrated-moderate-240k | 71.5066 [42.4523, 77.5956] | 68.9947 [44.4241, 74.0383] | 0.7053 [0.4030, 0.7656] |
| collision-240k | 71.3815 [53.1777, 76.7055] | 68.7903 [51.0740, 73.3237] | 0.7071 [0.5231, 0.7594] |
| low-stagger-35k | 14.6258 [8.7164, 15.7035] | 21.2483 [14.1419, 22.5196] | 0.1212 [0.0681, 0.1234] |
| mixed-cost-35-140-240k | 48.8076 [40.5081, 49.6117] | 49.9853 [43.2627, 50.9473] | 0.4697 [0.3859, 0.4771] |
| near-candidate-450k | 78.9475 [76.8908, 84.8364] | 72.3463 [68.8868, 77.0323] | 0.7877 [0.7704, 0.8422] |

The displayed worker-U values summarize the 48 PCAS runs per stratum as
median [minimum, maximum]. The independent pair summaries also retain CPU-U
deltas, but this report does not treat them as a causal CPU effect.

## Policy decision-cost overhead

This is a separate telemetry summary, not a latency result. For each EDF and
PCAS run in the matched EDF-to-PCAS block, the raw decision file's
`decision_duration_ns` was filtered to `SELECTED` plus `WAIT` outcomes. The
per-run arithmetic mean is summarized across the six runs in each stratum as
`median [minimum, maximum]`, in ns. The delta is the difference between those
two six-run medians, **PCAS minus EDF**. EDF uses its `decisions.csv`; PCAS uses
the audited `decisions.pcas.v2.csv`. These are recorded under-lock decision
durations, not total runner CPU time.

All five strata had six EDF and six PCAS runs, zero missing decision durations,
and zero trace loss. Each included run contributed 240 selected+WAIT rows,
except near-candidate, which contributed 210 per run because of its offered
schedule. No EDF or PCAS WAIT rows occurred in this block; the denominator is
therefore selected rows in these data, while the filter remains
`SELECTED+WAIT` for a consistent definition. `NO_READY_IDLE` rows are excluded
and counted separately by the packet; they are not silently treated as policy
decision cost.

| Stratum | EDF mean decision ns | PCAS mean decision ns | PCAS - EDF median delta ns | Runs / rows per run / missing |
|---|---:|---:|---:|---|
| calibrated-moderate-240k | 300.744 [254.933, 311.604] | 1,627.548 [1,478.696, 2,652.154] | +1,326.804 | 6+6 / 240 / 0 |
| collision-240k | 257.667 [235.204, 346.137] | 893.146 [796.133, 1,317.217] | +635.479 | 6+6 / 240 / 0 |
| low-stagger-35k | 310.002 [302.942, 326.946] | 2,301.354 [1,984.696, 2,716.696] | +1,991.352 | 6+6 / 240 / 0 |
| mixed-cost-35-140-240k | 304.740 [261.079, 341.604] | 2,189.021 [1,761.754, 2,466.971] | +1,884.281 | 6+6 / 240 / 0 |
| near-candidate-450k | 235.360 [144.000, 270.643] | 1,116.664 [928.614, 1,760.486] | +881.305 | 6+6 / 210 / 0 |

These observed decision-cost differences are consistent with additional PCAS
policy work in this packet, but they do not establish a system-wide overhead,
an end-to-end performance penalty, or a causal contribution to deadline misses.

## Prediction budget and protocol deviation

R19's revised code uses a shared prediction-step budget per `select_pcas`
decision. The audit found 84,240 budgeted decision rows in 360 runs; maximum
was 61 steps per decision and 227 summed steps per run, with zero decision or
run-sum exceedances. The preregistration wording incorrectly described 10,000
as "per run". The implementation resets the budget per dispatch decision, so
the wording and implementation differ. This protocol deviation is reported,
not silently reinterpreted as a per-run limit.

## Provenance, earlier errors, and limitations

The public evidence is aggregate-only and excludes private paths, seeds, run
identifiers, host identifiers, raw traces, and secrets. The final corrected v3
JSON was reconciled against the retained raw packet audit; the raw packet's
3,600/3,600 artifact-hash result is intact. No external attestation is
available.

Earlier analysis had two material errors: it treated the owner data as the
final authority despite deadline-miss and unknown-state reconciliation issues,
and it did not make the `q*n` versus `q*(n-1)` percentile ambiguity explicit.
The corrected v3 analysis now reports exact misses, freshness separately, and
both quantile conventions. During a later read-only audit, the previously
derived v3 analysis files were overwritten; the pre-overwrite bytes are
unavailable. Earlier snapshots remain separate, but this incident means the
current v3 file cannot be described as an unchanged chronological artifact or
as independent external attestation. This report states that provenance rather
than concealing it.

The study is limited by single-host/fixed-schedule conditions, unisolated host
scheduling, descriptive six-pair summaries, freshness censoring, the quantile
convention ambiguity, and the absence of a generalized causal design. These
results do not establish a universal PCAS benefit, component contribution,
real-vehicle behavior, or safety property.
