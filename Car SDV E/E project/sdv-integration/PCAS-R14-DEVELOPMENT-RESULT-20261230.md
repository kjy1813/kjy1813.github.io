# PCAS R14 development result

Status: `PUBLIC SANITIZED`, corrected descriptive development evidence. This
document reports a synthetic, CPU-only, single-process user-space dispatch
experiment. It is not a production, safety, schedulability, WCET, hard-real-time,
causal, superiority, or security result.

R14 measured the earlier PCAS prototype. Later development changed its WAIT
counterfactual to model queued and forecast execution on a common predicted EDF
timeline and added a shared prediction-step budget. R14 therefore does not
measure the performance or correctness of that revised implementation.

## Scope and policy roster

The preregistered five-policy roster was:

1. `EDF`: earliest-deadline-first baseline.
2. `fixed-guard`: cost-independent guarded baseline.
3. `release-EDF`: release-aware EDF baseline.
4. `cost-slack`: release-aware cost-slack baseline.
5. `PCAS`: the development policy under test.

The corrected quantitative extract below contains the EDF-versus-PCAS comparison,
four PCAS component ablations, and a separate fixed-guard WAIT intervention. It
does not substitute unreported policy comparisons or treat the five-policy roster
as evidence that every pair was measured in this extract.

## Reconciled experiment

- 36 complete manifests, 432 runs, 216 matched pairs, and 103,680 offered jobs.
- 2,160 declared bundle artifacts were checked; 2,160 passed.
- 226 frozen packet SHA-256 entries were checked; 226 passed.
- All 432 runs and all 432 deadline cross-checks passed their artifact/accounting
  checks. `PASS` means the run bundle was complete and internally reconciled; it
  does not mean that every offered job met its deadline.
- No dropped or unfinished terminal prefix and no unknown terminal state was
  observed in this packet.

### Outcome definition

A deadline miss is every offered release that was not `COMPLETED_ON_TIME`:

`misses = offered_count - completed_on_time_count`.

Across the packet: 98,833 completed on time, 4,725 `LATE`, and 122
`EXPIRED_RESULT_FRESHNESS_LIMIT`, for 4,847 unique deadline misses. The 122
freshness-expired rows are included in that miss numerator, not silently removed.
The earlier independent draft counted only `LATE` as a miss; that analysis is
superseded and left untouched. The corrected successor is the analysis reported
here. Freshness classes remain separate (`VALID`, `STALE`, `UNKNOWN`, and
`NOT_EVALUATED`). Collision strata contained 4,835 deadline misses and 121
 expired-prefix rows across both arms.

The source-sample accounting independently recorded 630,258 generated samples,
246 missed source ticks, 122 stale/freshness-expired outcomes, and zero unknown
freshness outcomes. Source-tick misses and result freshness outcomes are retained
as separate dimensions; neither is silently converted into a completed result.

## Interpretation of deltas and denominators

The tables report right policy minus left policy in nanoseconds. A positive
latency delta means the right policy had a larger observed latency; a negative
delta means the right policy had a smaller observed latency. A positive miss
delta means more misses on the right; a negative value means fewer. Each row is
the median, minimum, and maximum of six manifest-declared matched-pair deltas,
not an arm-level median. Each run offered 240 jobs. The 240-job matched latency
denominator applies when all jobs were usable; collision rows can have 226--240
usable observations because non-delivered/censored samples are retained separately;
late delivered results remain in latency samples.

P50, p95, and p99 are descriptive floor-index percentiles. P99 requires at least
100 usable observations and is not a significance test. No p-values, confidence
intervals, or significance claims are reported.

## EDF versus PCAS

| Stratum | p50 delta median [min,max] ns | p95 delta median [min,max] ns | p99 delta median [min,max] ns | miss delta median [min,max] |
|---|---:|---:|---:|---:|
| low-stagger-35k | 1,280.0 [-2,943, 6,751] | -8,432.0 [-100,770, 145,730] | 2,384.0 [-87,297, 216,099] | 0.0 [0, 0] |
| calibrated-moderate-240k | -86,513.5 [-499,431, 137,601] | 12,481.0 [-223,427, 438,790] | -16,608.0 [-113,314, 446,694] | 0.0 [0, 0] |
| collision-240k | 2,976.0 [-82,977, 154,210] | 11,632.0 [-21,248, 273,316] | 38,976.5 [-147,042, 252,612] | -7.0 [-25, 18] |
| mixed-cost-35-140-240k | 2,752.5 [-3,936, 10,625] | 4,592.5 [-79,169, 162,850] | 46,832.5 [-95,138, 132,930] | 0.0 [0, 0] |

The observed EDF comparison is mixed rather than a clear PCAS benefit. PCAS had
a lower median p99 only in the calibrated-moderate stratum; it was higher in the
other three strata, with broad pair ranges. Miss deltas were zero in three strata
and favored PCAS by a median of seven jobs in collision, but the collision range
included both directions. This is not evidence of general improvement.

## Four PCAS ablations

Each row is `ablation - PCAS` using the same delta convention. The intended
question is component contribution, not whether an ablation is a production
policy.

| Ablation | Stratum | p50 delta median [min,max] ns | p95 delta median [min,max] ns | p99 delta median [min,max] ns | miss delta median [min,max] |
|---|---|---:|---:|---:|---:|
| no-counterfactual | low-stagger-35k | -2,015.5 [-112,897, 6,144] | -45,200.5 [-144,065, 172,227] | -16,673.0 [-98,625, 153,635] | 0.0 [0, 0] |
| no-counterfactual | calibrated-moderate-240k | 76,449.5 [-192,546, 196,420] | -6,960.0 [-462,182, 465,542] | 12,896.5 [-344,677, 694,410] | 0.0 [0, 0] |
| no-counterfactual | collision-240k | -512.5 [-226,244, 162,209] | 4,351.5 [-249,027, 12,000] | 14,464.5 [-198,499, 124,354] | -1.0 [-19, 18] |
| no-counterfactual | mixed-cost-35-140-240k | 3,552.5 [-156,482, 171,586] | -9,039.5 [-33,184, 46,370] | -75,136.5 [-207,331, 66,273] | 0.0 [-3, 0] |
| no-risk-gate | low-stagger-35k | -1,071.5 [-6,943, 7,424] | -148,130.5 [-175,139, 151,650] | -132,353.0 [-3,408,654, 45,441] | 0.0 [-1, 0] |
| no-risk-gate | calibrated-moderate-240k | 7,696.0 [-31,937, 741,514] | 2,080.0 [-50,273, 29,568] | -71,601.0 [-177,763, 90,434] | 0.0 [0, 0] |
| no-risk-gate | collision-240k | 9,216.0 [-116,770, 844,363] | -5,328.5 [-130,593, 45,216] | -26,224.5 [-323,684, 196,610] | -2.0 [-12, 4] |
| no-risk-gate | mixed-cost-35-140-240k | -15.5 [-8,704, 3,552] | -2,127.5 [-78,434, 111,682] | 12,624.5 [-105,281, 116,449] | 0.0 [0, 0] |
| no-alternative | low-stagger-35k | -1,521.0 [-7,233, 768] | -8,448.5 [-157,922, 36,512] | 4,688.5 [-106,241, 143,746] | 0.0 [0, 0] |
| no-alternative | calibrated-moderate-240k | 37,377.0 [-127,010, 765,195] | -17,247.5 [-150,817, 16,832] | -90,529.5 [-258,339, 98,016] | 0.0 [-2, 0] |
| no-alternative | collision-240k | 5,280.0 [-191,842, 147,362] | -18,048.5 [-224,164, 362,533] | -150,082.0 [-371,173, 246,628] | 2.5 [-39, 21] |
| no-alternative | mixed-cost-35-140-240k | -1,119.5 [-4,449, 3,649] | -4,272.0 [-27,489, 19,808] | -31,440.5 [-122,658, 121,281] | 0.0 [0, 0] |
| no-wait | low-stagger-35k | 848.0 [-768, 61,090] | -11,136.5 [-178,658, 12,321] | -4,255.0 [-172,163, 143,683] | 0.0 [0, 0] |
| no-wait | calibrated-moderate-240k | 18,287.5 [-475,015, 254,980] | 144.0 [-33,216, 18,656] | 80,289.5 [-129,922, 177,603] | 0.0 [0, 0] |
| no-wait | collision-240k | 3,344.0 [-1,600, 236,163] | 31,984.5 [-168,163, 858,667] | -33,760.5 [-168,450, 1,693,752] | 8.0 [-2, 36] |
| no-wait | mixed-cost-35-140-240k | 1,504.0 [-195,235, 2,688] | 1,184.5 [-182,978, 14,528] | 22,032.5 [-192,162, 123,489] | 0.0 [0, 0] |

### Ablation conclusion

No ablation identifies a stable, general component contribution. The ranges cross
zero frequently and include adverse scenarios: for example, the no-wait arm had
a collision miss delta median of +8 with a range of -2 to +36, and the
no-counterfactual arm had a calibrated-moderate p99 median of +12,896.5 ns. The
no-alternative arm had a collision miss delta median of +2.5 with a range of
-39 to +21. These are adverse observations to retain, not reasons to relabel an
ablation as a success.

The no-wait PCAS feature was not activated in the observed PCAS arm: actual PCAS
WAIT count was zero. Therefore this experiment cannot determine a causal
contribution from PCAS WAIT suppression. The no-wait rows are an observed
ablation comparison, not proof that WAIT is unnecessary or beneficial.

Across all comparisons, full-PCAS action counts were `FAST=26,537`,
`FORCED_DEFER=2,256`, `ALTERNATIVE=4`, and `FALLBACK=3`. Actual PCAS `WAIT` was
zero. These are aggregate action counts across the comparison set, not counts
from one arm alone. The four `ALTERNATIVE` and three `FALLBACK` events are too
sparse for a reliable causal or performance conclusion.

## Separate fixed-guard WAIT intervention

This is a control intervention, not the PCAS no-wait result. The comparison is
`fixed-guard` versus `fixed-guard-no-wait`, with WAIT observed on the control side
and suppressed by the intervention side where applicable.

| Stratum | p50 delta median [min,max] ns | p95 delta median [min,max] ns | p99 delta median [min,max] ns | miss delta median [min,max] |
|---|---:|---:|---:|---:|
| low-stagger-35k | 1,680.5 [640, 129,538] | 106,417.5 [5,504, 185,922] | 72,161.0 [8,545, 705,417] | 0.0 [0, 2] |
| calibrated-moderate-240k | -47,120.5 [-543,688, 540,103] | -87,713.5 [-521,672, 499,014] | -142,786.0 [-430,501, 551,591] | 0.0 [0, 0] |
| collision-240k | -62,785.0 [-577,255, 352,581] | -3,263.5 [-42,144, 189,699] | -2,752.5 [-188,898, 284,965] | -13.5 [-30, 39] |
| mixed-cost-35-140-240k | 399.5 [-3,297, 9,984] | 3,824.5 [-44,033, 66,210] | -7,376.5 [-22,240, 63,520] | 0.0 [0, 0] |

Observed control WAIT counts were 4, 406, 0, and 0 for low-stagger,
calibrated-moderate, collision, and mixed-cost respectively. The suppression side
had 0, 359, 0, and 0 `WAIT_SUPPRESSED` actions in the versioned PCAS sidecar;
these are not WAIT rows in the legacy decisions CSV. In calibrated-moderate, the suppression-minus-control p99
median was -142,786 ns with range [-430,501, +551,591] and both sides had zero
misses. The differing event counts are a state-dependent observation, not a
general causal estimate; no general significance or benefit is claimed.

## Provenance, privacy, and integrity

The public result retains only aggregate values and sanitized labels. It excludes
private host paths, seeds, run identities, machine identifiers, secrets, and raw
bundles. The private packet's frozen binary, manifests, and artifacts were
validated by SHA-256, including 226/226 frozen checksum entries; no external
attestation was available. The exact preregistration digest and implementation
digest are therefore internal provenance evidence, not an independently attested
public claim.

The source workload was synthetic CPU work. The testbed owner confirmed the
intended testbed. Execution order was fixed and counterbalanced, but CPU/GPU
exclusivity and continuous hardware isolation were not established. The configured 1 ms uncertainty was an
input setting, not a measured clock-uncertainty result. The end-to-end synthetic
CPU chain was not measured. Runtime active-window CPU accounting and child
`RUSAGE` accounting remain distinct metrics and are not interchangeable.

## Correction and retained failures

The initial independent analysis incorrectly treated only `LATE` as a deadline
miss. It is superseded by the corrected definition above; the untouched draft is
not used for these conclusions. Earlier run/history issues remain preserved: a
prior R13 sequence stopped after 16 valid paired manifests because of an identity
mismatch, then encountered one `UNKNOWN` and a later `UNATTEMPTED` state. A
delegated source-capture edit was restored from its archive and its 193/193
checksums were reverified; changed copies were preserved and not relabeled.

These results are developmental, not holdout evidence. They do not establish a
performance advantage, an ablation contribution, a WAIT-suppression benefit, a
production safeguard, privacy/security assurance, or a hard timing guarantee.
