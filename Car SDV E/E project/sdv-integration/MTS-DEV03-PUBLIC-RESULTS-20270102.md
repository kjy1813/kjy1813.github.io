# MTS DEV03: developmental results and current status

**Later update:** The source and current-runtime parity tests in this branch are
later than the historical snapshot described below. For the corrected tagged
cohort and its limitations, see [corrected tagged results](MTS-TAGGED-DEV03-CORRECTED-RESULTS-20270102.md).
The historical test and blocked conclusions below are retained as observations
about their respective snapshots, not assertions about the newer implementation.

**Correction, 2027-01-02:** A later tagged real-clock L3 cohort is invalid
because an independently reproduced identity-binding defect undermines its
capability trust boundary. Do not use that cohort for activation, correctness,
or performance claims. See [identity correction](MTS-TAGGED-IDENTITY-CORRECTION-20270102.md).

## Publication and source boundary

This document reports historical local synthetic experiments, not a validated
release. It does not publish the MTS implementation or its tests. The current
MTS source remains uncommitted because the restored, unweakened current-runtime
`mts_eq_temporal_live_tests` fails: the reported full run passed 45 of 46 tests.
Current L3 live temporal regions and cross-call reuse are disabled; the restored
test expects live temporal behavior. The cause is not declared resolved.

The successor experiment used an earlier frozen source snapshot, not the current
worktree: at least `src/runtime.cpp` differs. Its embedded commit and dirty state
were not established. The earlier DEV03 gate recorded base commit
`b6ef0059f63634613b97dabf9a916e2e84e95c2b` with a dirty tree, but complete source
identity between that gate and the successor is not established. Neither that
commit nor this documentation commit identifies the uncommitted implementation
as tested. Hosted CI checks committed PR content only; it cannot validate the
uncommitted MTS source or reproduce the historical experiments.

## Successor campaign

The successor was locally executed and analyzed. All 320 permitted invocations
reported success: 150 controlled logical-clock fault fixtures, 160 profile-off
timing runs, and 10 separate profile-on diagnostics. Forty L3 and L3-recovery-off
timing cells were blocked, not run, because temporal/clock-epoch review was
inconclusive. L3 appeared only in the bounded logical fault fixtures. The local
snapshot Release gate reported 43/43 tests passed, excluding the sandbox-commit
provenance test; this is not the current-runtime 45/46 result.

A separate read-only audit recomputed selected counts and checked local recorded
hashes. It did not execute the workload or provide independent human review,
external custody, complete build provenance, or a correctness certification.
Fault comparisons found zero differences in selected admission counts and
task/sequence/stage/logical-time trace fields across 105 comparisons against L0;
these limited fields do not prove complete decision or state equivalence.

Each timing arm below comprises 20 runs across four geometries and five repeats,
with 1,200 offered jobs. Pooled counts are accounting summaries, not a
workload-matched ranking. Misses and stale counts can overlap; source misses are
events, not jobs or trace loss.

| Arm | On time | Deadline misses | Freshness stale | Source-missed events |
|---|---:|---:|---:|---:|
| EDF | 1200 | 0 | 0 | 0 |
| Fixed guard | 1123 | 77 | 23 | 0 |
| PCAS | 1199 | 1 | 0 | 0 |
| Optimized PCAS | 1194 | 6 | 5 | 0 |
| MTS L0 | 1200 | 0 | 0 | 6 |
| MTS L1 | 1200 | 0 | 0 | 0 |
| MTS L2 | 1200 | 0 | 0 | 3 |
| L2 recovery off | 1200 | 0 | 0 | 0 |

Nine source-missed events mean actual source streams were not identical; all
outcomes remain included. Two live scenario/repeat/arm comparisons had terminal
or freshness differences against L0, involving seven job identities. Different
timing and interleavings do not establish a same-state selector defect or its
cause, but preclude a live-equivalence claim. A separate deterministic fixture
also showed an L0/L3 TTL-before-work versus TTL-after-work difference caused by
an additional clock sample in the historical live path.

## Earlier DEV03 and limitations

The earlier, distinct DEV03 packet recorded 40/40 tests with the same provenance
test excluded, 27 logical fault cases, 72 profile-off timing runs, and two
separate diagnostics. It included L3 timing before the successor's inconclusive
review blocked those cells; those historical observations do not clear that
block. An earlier intermittent clock-fixture failure remains unresolved despite
later passing runs. The earlier live comparisons also had terminal/freshness
differences, so they do not establish equivalence.

These are local synthetic developmental observations, not holdout validation,
independent human approval, safety, WCET, hard-real-time, causal superiority,
physical ECU behavior, or live-equivalence evidence. Five successor repeats,
fixed rotation, instrumentation effects, non-identical live streams and
incomplete isolation limit interpretation. Logical-clock faults do not establish
loaded physical fault timing. L3 timing remains blocked and its temporal/epoch
review remains inconclusive; no L3 performance claim is made. Raw evidence and
analysis are not included in this public document, so these summaries alone do
not provide independent reproducibility or external attestation.
