# Study-input correctness gate design

Status: PREREGISTERED functional test policy, before implementation and
candidate evaluation. This is not a performance experiment, study approval,
or independent reviewer attestation. Existing packets remain unchanged.

## Inputs

Use the actual built-in `cpu-dependency` robust input and all twelve inputs
specified by the P12 plan: diversified-v1, train, F=8 or 16, four nodes,
three allowed nodes per function, two scenarios, seeds 31001/31009/31013,
fan-out 1 with zero colocation pairs or fan-out 3 with two colocation pairs,
zero separation pairs, node CPU 4000000, node memory 100000000, link bandwidth
1000000, robust objective, scenario weight 1, CPU weight 10, traffic weight 1,
CPU scale 1000000 and traffic scale 1000000. Use the actual fixture providers.

## Deterministic candidate policy

For the five-function CPU control, enumerate all 2^5=32 node-index vectors;
there are no route indices. For every diversified input, evaluate exactly
`2*F+4` records, in this order: all functions use allowed option 0; all use
option 2; function i uses option i modulo 2; then, for each function in order,
change only that function from the all-option-0 vector to option 1 and then
option 2. Finally repeat the all-option-0 vector with the first edge's route
index advanced by one modulo its route candidate count. The first `2*F+3`
records choose each edge's first route with matching assigned endpoints. The
last record is deliberately endpoint-incompatible. Candidate selection does
not consult feasibility, objective values, solver results or timing.

## Correctness and limitations

Implement independent integer feasibility, ordered-issue and objective
arithmetic for these exact provider domains. Compare the expected result to the
full candidate evaluator and the seven P12 arm paths, including exact cache-key
hits and dependency fallback on diversified inputs. For the CPU control, test
all five one-function anchors for every vector and compare the finite optimum.
For each actual input also run the seven search controls with deterministic
nonbinding clocks and the logical cap 500, and independently re-evaluate every
returned candidate. This is a functional path check, not a recreation or timing
of the wall-regime experiment. No complete enumeration of diversified inputs is
claimed; sampled negatives and overflow exclusions must be explicit.

Report configuration, a clearly labelled noncryptographic semantic fingerprint,
record counts, statuses, path activations/fallbacks and mismatches. Hashing or
signing a source/binary archive remains the separate downstream provenance gate.
No wall time, RSS, speedup or scientific-generalization claim follows.

The independent arithmetic supports only the bounded domains checked in
`tests/cfgr_study_oracle.hpp`: at most 16 functions, four nodes, two scenarios,
42 edges, one-link routes, per-function execution at most 1000000 ns, exact
1000000/10000000 ns control/diversified periods, CPU capacities at least
4000000 microcores, payload at most 1024 bytes, rates at most 100/1 and unit
scenario weights. Consequently CPU load is at most 16000000 microcores, the
scaled peak at most 4000000 ppm, and weighted routed traffic at most 8601600
bytes/s. The configured objective numerator is below 10^14 and denominator at
most 2000000000000, so the fixture arithmetic is below uint64 and exact-double
limits. No overflow outcome exists in these supported study fixtures; this gate
does not inject an artificial overflow or claim general overflow coverage.

The generator's identity is the exact configuration plus the full semantic
FNV-1a-64 fingerprint printed by the driver. This is a drift detector, not a
cryptographic digest. Each of the seven logical-cap-500 search arm lines prints
its returned index vectors, objective numerator and denominator, independent
comparison result and observable work/activation counters. Incremental-objective
execution remains unobservable at search level. These functional candidates
are not historical P12 results and do not establish the result of a timed run.
