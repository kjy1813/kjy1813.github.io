# MTS DEV03 E: bounded gate and exploratory results

This append-only report describes a separate synthetic developmental AGX study.
It does not resume or revise the stopped C or D campaigns, nor supersede the
[stopped follow-up correction](MTS-DEV03-FOLLOWUP-STOP-CORRECTION-20270102.md).
The owner approved a prospective E gate that separates bounded same-state
correctness checks from observed outcomes in different live processes. Live
differences are retained, not treated as same-state failures or discarded.

## Design and recorded gate

The plan had ten arms (EDF, fixed guard, reference PCAS, optimized PCAS, MTS
L0-L3, and L2/L3 with recovery off), nine scenarios and ten cyclically rotated
repetitions per arm and scenario: 900 profile-off timing rows. Ten additional
profile-on normal rows are separate diagnostics, not pooled with timing rows.
Each row offered 60 synthetic jobs. The local ledger records all 910 planned
rows started and finished successfully, without retries; this is a record
reconciliation, not independent witnessing of execution or host isolation.

The predeclared E stop gate compared a linear scan of active forecast leaves
with the accelerated forecast query, then compared the selected forecast and
PCAS decision on the same locked candidate projection, timestamp and options.
It also checked temporal-shadow, boundary-shadow and commit mismatch counters;
a detected mismatch was specified to stop the campaign. The PCAS decision
reference uses the production `select_pcas`, not an independent PCAS
implementation. The check is bounded: it does not cover all scheduler state,
interleavings or physical events, and excludes early TTL-expiry returns,
rejected admissions, EDF and fixed guard. Zero counters without checks are not
passes.

The profile-off records contain 43,120 same-state checks, plus 480 in the
separate diagnostics. No listed state, decision, temporal-shadow,
boundary-shadow or commit mismatch was recorded. These observations do not
establish full same-state equivalence. The local read-only audit rederived
counts from recorded files; it was AI-assisted, not an external human audit,
rerun, rebuild or independent attestation.

## Job accounting and live differences

Each profile-off scenario offered 6,000 jobs. Counts aggregate different arms
for accounting, not a workload-matched ranking. Rejections are not terminal
jobs; deadline misses can overlap expiry and must not be added to terminals.

| Scenario | Accepted | Rejected | On time | Late | Expired | Recorded misses |
|---|---:|---:|---:|---:|---:|---:|
| normal | 6,000 | 0 | 5,999 | 1 | 0 | 1 |
| medium | 6,000 | 0 | 6,000 | 0 | 0 | 0 |
| high | 6,000 | 0 | 5,310 | 690 | 0 | 690 |
| simultaneous | 6,000 | 0 | 5,982 | 18 | 0 | 18 |
| mixed | 6,000 | 0 | 6,000 | 0 | 0 | 0 |
| jitter | 6,000 | 0 | 5,999 | 1 | 0 | 1 |
| overrun | 6,000 | 0 | 5,493 | 507 | 0 | 507 |
| mismatch | 5,920 | 80 | 5,920 | 0 | 0 | 0 |
| freshness | 6,000 | 0 | 5,994 | 3 | 3 | 6 |
| total | 53,920 | 80 | 52,697 | 1,220 | 3 | 1,223 |

The 80 intentional mismatch admissions rejected by PCAS-family arms have no
terminal and are not missing completions; EDF/fixed accepted corresponding
requests. There were no recorded drops, queue-full events or handler failures.
The ten profile-on diagnostics offered and completed 600 jobs on time.

Across profile-off arms, 184 distinct scenario/repetition/job keys had more
than one admission code or terminal status/reason signature: normal 1, medium
0, high 111, simultaneous 18, mixed 0, jitter 1, overrun 37, mismatch 10 and
freshness 6. The mismatch keys include expected cross-policy admission
differences. This narrow signature omits dispatch and internal state; arms ran
in separate processes with potentially different event times and states. The
differences neither prove a selector fault nor establish a cause, while zero
differences do not establish internal equivalence.

## Activation, timing and limitations

Profile-off L3 and L3-recovery-off recorded 89 temporal uses in total and zero
cross-call temporal reuse hits. Commit reuse is not cross-call reuse or
dequeue-time certification. No cross-call reuse was exercised: its correctness
and performance coverage is missing, not a measured zero effect. Temporal use
was not observed in freshness or mismatch under either recovery setting, nor
in L3-recovery-off for medium, high, simultaneous, mixed, jitter or overrun.
Those cells are missing activation coverage, not zero effects.

Freshness rows recorded 6,000 checks: 5,997 valid, three stale and zero unknown;
the source timestamp was a same-process synthetic sample, not an independently
authenticated physical release. Freshness was not evaluated in other scenarios;
physical source misses are unknown. Jitter recorded 122 exceptions; overrun
recorded 2,941 exceptions and 1,962 recoveries. These aggregate counts include
natural events and cannot be attributed to the injected job; sampled counters
are post-batch, not exact transition times.

Profile-off means phase profiling off, not tracing off. Tracing, output,
sampling and the same-state scan add overhead; decision intervals include the
audit but exclude subsequent commit validation. Process CPU includes all
threads, waiting, output and instrumentation. As a descriptive example only,
normal L0 had 600 decision samples with nearest-rank p50/p95/p99 of
3,872/17,120/20,000 ns and 600 event-to-terminal samples with
480,676/882,440/1,131,850 ns. Rejected jobs have no terminal latency. The
profile-on diagnostics are not a matched trace-off control. No causal ranking,
speedup, worker saturation, WCET, safety, hard-real-time or release-readiness
claim follows.

## Evidence and provenance boundary

Local consistency checks recorded the following E-owned binary SHA-256 values:

| Binary | SHA-256 |
|---|---|
| profile-off | `8285beaff9ba4f2477b3a205a9d667ca8315d7bd58e1e9babdf7850ff59e866c` |
| profile-on | `4a868e8e3c0c6ed4347237808ca9b2b2687c37ce8a562f412f8bb93bf89dc222` |

Local hashes do not prove source-to-binary correspondence, independent custody,
execution time or complete toolchain provenance. The generated profile-off
provenance header had no known source commit; the Git provenance integration
test was excluded. Recorded preflight results were 220/220 profile-off tests
before a final runner-only sampling edit and 7/7 focused tests afterward, not
an independently repeated full test run. Stop-helper fault injection does not
exercise every runtime mismatch path. Named-process polling at 20 ms is not
host isolation. Power, energy, physical source misses and continuous thermal
and frequency history are unknown.

E-specific audit and harness code and raw records remain non-public: full
portability and independent validation have not been established. This report
alone is not independently reproducible evidence. Hosted CI validates only
the committed PR content, not the private E binaries, experiment or dirty local
source. D remains stopped at 72 of 245 starts with 173 unattempted after its
distinct live-outcome gate; C remains stopped at six starts with 239 unattempted
and incomplete provenance. Neither stop is retroactively relaxed by E.
