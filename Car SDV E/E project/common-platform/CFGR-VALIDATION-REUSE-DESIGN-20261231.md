# CFGR validation reuse design

Status: PROPOSED, with input-validation reuse, exact-cache, restricted
model-phase reuse and one-function CPU-dependency arms implemented. No arm is
performance-validated. This is an AI proposal, not an owner decision. The
existing P07, DEV01, V2 and raw records are unchanged.

## Observation and counterhypothesis

The V2 structural profiling report, section 2, describes one instrumented
synthetic F=16, seed-1103, group-four diagnostic. It observed 10,068 candidate
input validations and 10,068 populated mapping validations; 2,396 of 10,068
exact assignment-and-route occurrences repeated. Wrapped validation time and
the repeat fraction are diagnostic observations, not general speedup claims.
The empty-mapping validation is only part of input validation. Observer timing
is perturbed; candidate-validation regions overlap and must not be added.

The counterhypothesis is that snapshot copying, exact key comparison, cache
storage and instrumentation cost more than saved work, or that the affected
workload has too few repeats. Partial invalidation may often cover the whole
model. No performance inference follows from the duplicate count alone.

## Correctness and controls

Keep ordinary defaults and APIs unchanged. Independently opt into immutable
input reuse, bounded exact candidate cache, existing incremental objective,
and adaptive partial validation. The required comparisons include full,
incremental objective only, input reuse only, cache only, input reuse plus
cache, adaptive partial, and all enabled. Each control must correspond to real
behavior and be exposed through the CLI; a full-validation fallback must not be
misreported as an implemented adaptive partial arm.

Validate input in the existing model, objective, route, numeric order before
checking candidate indices. Preserve shape validation before feasibility,
candidate status, mapping, complete ordered issues and issue fields, objective,
feedback, graph ordering, tie behavior and search termination. Every attempted
candidate consumes the same logical budget on cache hit and miss. Binding wall
deadlines can change the amount of completed work, so equivalence requires a
nonbinding or controlled clock and identical logical budgets.

An input reuse context must own an immutable copy or have an equally strong
versioned ownership guarantee, cover the problem, routes and objective, and
remain private to one invocation. Validation may be reused only for that
unchanged input. A bounded cache must compare the exact assignment and route
vectors, store the complete candidate result needed by callers, and have an
explicit capacity and eviction policy. It must not cross input ownership or
version boundaries. Account for cache storage, lookups, hits, misses, evictions,
physical input and populated validation calls, and instrumentation overhead;
distinguish measured allocated bytes from estimates.

The proposed exact cache uses an explicit entry-count capacity and FIFO eviction.
Its complete keys and results belong to one invocation with an owned immutable
input copy, including across its passes. A zero capacity disables it. Cache
hits consume the same route-evaluation budget and replay complete candidate
results, including ordered validation feedback. Entry count is not a byte or
RSS bound; variable-sized keys and results must be acknowledged separately.

## Partial validation and fail-closed boundary

The model-phase arm below is not changed-dependency partial feasibility. The
separately counted dependency arm supports a single scenario, no edges or
relations, zero function memory, no interface or zone requirements, and no
deadline violations for any allowed node. With valid allowed-node assignments
and provably nonoverflowing CPU totals, the full feasibility report then
contains only CPU-capacity issues in node order. A one-function move changes
only the old and new node loads. A correct implementation still has to prove
the preconditions on the immutable input, recreate the full mapping, reproduce
the exact ordered issues and fallback on all unsupported cases. A structural
estimator must compare changed-dependency work with a full scan; this proposal
is not a measured performance claim. Every returned incumbent, including one
returned at a budget boundary or after a cache hit, must receive a fresh full
validator check at the public search boundary. The dependency arm uses a
one-function delta against the pass seed, and the operation-count proxy compares
`functions + 2*nodes + 2 + ceil(functions*nodes/route_budget)` against
`2*functions + 2*nodes`. It is not calibrated timing or a speedup claim. Its
preconditions deliberately exclude memory, route, relation, affinity and
deadline interactions; violations fall back to the full validator. Final
verification is outside reported search wall time and the candidate budget.
An independent overall clock records entry-to-finalization elapsed and classifies
late verified availability separately from search termination. Final validation
failure has a distinct status, retains its ordered report, and clears candidate
and winning metadata. The outer owned input is established before optimized
search and remains the source for its snapshots and final verification.

Restricted arm: reuse only the model-valid result for an owned,
immutable input whose full solver-input validation succeeded. Candidate shape
and every feasibility check still execute in their original order, with no
assignment, route, relation, capacity or aggregate reuse. The current shape and
feasibility functions do not read the model-validation index maps. A feasible
partial report is checked again with the full validator before objective
evaluation; infeasible reports require exact differential tests. Any failed
input check prevents candidate work; an unsuitable work estimate uses the
ordinary full path. Model and route changes require a new owned snapshot. The
estimator compares a model-entry-count proxy with an eight-unit overhead proxy,
and requires a route-evaluation budget of at least three. It is a structural
work heuristic, not a measured performance prediction. Setup and full-verification
costs can exceed savings, especially on feasible workloads.

Any partial path needs exact dependency closure for old and new placements,
relations, scenarios, route links and aggregate capacities, including overflow,
and deterministic reconstruction of every issue in the original order. The
current feasibility validator emits memory overflow issues during the function
loop, then node capacity issues, relation issues, and scenario CPU/link issues.
An old issue signature or final aggregate alone cannot reconstruct those
interleaved emissions, especially after removed contributions or overflow.
If complete ordered equivalence cannot be established for a case, call the
full validator; if it cannot be established for the adaptive method at all,
leave that arm explicitly unmet rather than label full validation partial.

## Falsification and acceptance

Use independent finite enumeration and differential tests against the existing
full validator for all controls, including invalid input precedence, index
shape, route changes, infeasible multi-issue ordering, overflow, cache eviction,
mutable-input isolation, feedback, objective and tight logical budgets. Any
different status, mapping, ordered issue, objective, feedback or logical work
under a controlled clock falsifies correctness. An independently reviewed,
serial, matched-input, observer-aware benchmark can falsify the performance
hypothesis if lookup and bookkeeping outweigh saved validation. No timed
performance experiment is authorized by this record.
