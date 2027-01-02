# Corrected tagged DEV03 exploratory results

The earlier tagged real-clock cohort A is invalid: a capability could be
attached to distinct job identities when timestamp values matched. Do not use
its activation, correctness, or performance results. The later identity-bound
cohort B is a separate developmental observation, not a replacement holdout.

The local B campaign recorded 32 of 32 planned serial rows completing once,
eight per arm (L0 and L3, tagged and untagged). All 192 offered jobs had
recorded on-time terminal outcomes. Within each of eight blocks the recorded
terminal identity/status/reason, stage-5 start order, and aggregate checksum
matched across arms. Stage 5 is recorded immediately before the handler call,
not by an independent handler-entry observer. An aggregate checksum does not
establish per-job output identity or equivalence of all live interleavings.

Tagged L3 recorded 48 builds, uses, commit checks, and commit reuses, 48
invalidations, zero commit fallbacks, and zero cross-call temporal reuse hits.
The L3 path runs the PCAS shadow reference, included in its measured cost;
commit reuse is not a cross-call hit or dequeue-time certification. Decision
timing excludes later commit validation. The untagged arms still issue plans
and events but detach the capabilities; they are not an unmodified historical
baseline. These observations do not establish a causal speedup.

Each arm had 48 decision samples. Descriptive nearest-rank p50/p95/p99 values
in nanoseconds were 768/7072/7393 for L0 tagged, 736/6561/8288 for L0
untagged, 4640/25440/35008 for L3 tagged, and 928/8928/10144 for L3
untagged. Each p99 is the maximum of only 48 samples, not a robust tail
estimate or a ranking.

The experiment used one synthetic simultaneous six-job burst, one worker, no
TTL and no result-freshness metadata. Freshness outcomes were **not evaluated**;
zero freshness counters are not measured freshness results. There was no
TTL-boundary timing coverage. Capabilities bind runtime-issued values and job
identity but do not authenticate a physical event or caller-selected offsets.
Physical source misses, energy, thermal/frequency history, clock uncertainty,
and host-wide isolation are unknown. These results do not establish physical
ECU behavior, universal live equivalence, safety, WCET, or hard-real-time.

The campaign source inventory contained 184 files with SHA-256
`6dcd17125d1d803bf1f29b0d353131310df38e02212fc6c1029e39a660ca516c`.
The campaign recorded a Release profile-off gate of 214/214 non-Git tests,
including a separately supplied hash-checked historical counterexample; the
Git provenance test was excluded. A later isolated Release build of the same
inventoried source passed 214/214 default registered tests, including the Git
provenance test and excluding the historical test, which is not registered by
default. These counts describe different test sets. The historical capture
tests the former runtime, not the current one, and requires explicit source
and binary inputs; it is not run by standard hosted CI. Local hashes are
consistency receipts, not independent custody or build attestation. Raw
campaign artifacts and the captured binary are not published here.
