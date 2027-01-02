# MTS-EQ DEV03

## Current correction status

The subsequent identity correction requires an immutable runtime-issued plan
bound to the complete job ID and forecast index, plus a separately sampled
one-shot event from the same runtime epoch. Legacy capabilities and untagged
inputs remain eligible for ordinary reference admission but cannot activate
temporal L3. Plan indexes are unique within an issuer epoch; the same job ID
cannot be planned again in that epoch. An early event sample is rejected without
consuming the plan. These are logical runtime provenance guarantees, not proof
of a physical event or an independently verified clock domain. The earlier
tagged real-clock cohort is invalid; see
[identity correction](MTS-TAGGED-IDENTITY-CORRECTION-20270102.md).

L3 retains static and incremental representations and shadow-checks the temporal
decision against reference PCAS. Runtime-issued value-bound timestamp capabilities
gate live temporal regions and cross-call reuse: every configured forecast and
queued request must retain current-epoch provenance, otherwise the reference path
remains authoritative. The worker validates the temporal region using the
existing decision-completion clock sample; it does not add an L3-only sample.
L0's sampling sequence, the separate dequeue sample, and its TTL check remain
unchanged. The saved reference PCAS decision remains authoritative whether
temporal validation succeeds or falls back.
Any queued request with result-freshness metadata prevents temporal reuse because
its source timestamp is not capability-bound; existing freshness evaluation and
terminal accounting remain on the reference path.
Capabilities bind derived values, not physical events; caller-supplied offsets and
unobservable nonregressing clock-epoch changes are not authenticated. Independent
review is required before any L3 timing experiment. The current-runtime live test
uses capability-issued fixture setup and replaces the historical mode-2 and mode-9
expectations with stronger parity assertions for the changed behavior. It compares
handler counts, terminal statuses and reasons, and clock-call counts across ten
scripted clock modes. The captured historical source preserves the previous
assertions, including the divergent mode-2 case and the mode-9 clock-failure case, and its captured
binary runs separately. The optional historical CTest lane requires both
`MTS_HISTORICAL_TEST_BINARY` and `MTS_HISTORICAL_TEST_SOURCE`, checks their hashes,
and is not enabled in standard CI. It tests the captured runtime, not the current
runtime, and cannot substitute for the current live test.

This opt-in research path preserves PCAS decisions and does not implement a
changed-policy arm. No safety, WCET, hard-real-time, or performance claim is
made. The existing PCAS selector, admission, TTL, freshness, terminal outcomes,
and reference forecast tree remain authoritative.

`--mts-eq-level l0|l1|l2|l3` selects respectively the reference index, static
periodic latest-start metadata, static metadata plus the incremental periodic
index, and those representations plus exact-state decision certificates.
L3 certifies the existing forced-defer branch and a non-forced EDF fast branch.
The latter requires positive costs for every queued candidate, the reference
EDF tie-break and no forced defer, a guarded baseline finish no later than its
deadline, and either no selected forecast or one known, fresh, sufficiently
confident future forecast with budget available and no threatened latest-start
boundary. Multiple or uncertain forecasts, disabled risk gate and other cases
use reference PCAS. Forecast preparation step and work counters remain charged
exactly as in the reference branch. Equality at deadline or latest-start is
accepted; exceeding either falls back.

The live fast boundary is an **exact-current-state** shadow certificate. The
existing admission, TTL, forecast exception and recovery logic remain
authoritative; unknown inputs fall back to reference.

### Replay temporal region

`mts_eq::replay` implements a nonzero logical-time region for the
no-selected-forecast EDF fast branch. Its caller supplies the PCAS candidate
projection, job identities and all TTLs,
PCAS options, a nonzero version and query time, logical commit time, a complete
fresh forecast query with an empty result, a known-empty entire active reference
forecast set, and an authoritative validity endpoint for all remaining
time-dependent metadata/arrival checks. A merely empty lookahead result is not
enough: another active forecast could enter the horizon before commit. Missing,
nonempty, or uncertified forecast/authority information fails closed. The version must change on **every**
arrival, including rejected/unexpected arrivals, queue/forecast/configuration
mutation, exception or recovery, and clock-epoch change; callers must prevent
version wrap/ABA. The projection does not contain handlers, priorities or
freshness specifications; their immutability is a caller/version assumption,
not independently verified by this helper. A caller-provided flag or version
is not itself proof that these requirements were fulfilled.

For initial logical time `t`, selected cost `c`, guard `g`, and selected deadline
`D`, the builder requires `D - g - c - t >= 2` without overflow. It sets
`Cmax = c + floor((D - g - c - t)/2)` and `valid_through` to the minimum of
`D - g - Cmax`, the supplied authority endpoint, each saturated defer cap minus
one, and each TTL minus one. It
rejects an empty or zero-width interval. All queue ordering/identity/deadline/
defer fields and every TTL remain exact. At reuse the selected cost may vary in
`[1,Cmax]`, all other candidate costs independently in `[1,UINT64_MAX]`, and
configured jitter in the validated runtime range, simultaneously; all other
PCAS options remain exact. The forecast query must again be complete and empty,
the full active reference forecast set must remain known empty, the authority
endpoint must remain the same,
and the version and discrete snapshot must match. Jitter is not added to PCAS
cost: a fresh forecast query is required at each use instead. Unknown input,
time regression, expired TTL/defer, an out-of-range cost, changed version,
new forecast or queue member, and malformed region all fall back. An existing
region that fails validation is discarded and the current decision uses the
reference selector rather than another certificate.

Reuse accepts only `valid_from <= query_time <= commit_time <= valid_through`.
Thus the **supplied logical** commit time cannot exceed the selected deadline.
The helper rederives the region on use to detect malformed state.

### Live guard and historical timing counterexample

The live L3 implementation uses the helper only when all reference-tree forecast leaves were removed, every configured
forecast has been observed, metadata remains trusted, and the current query is
empty. The implementation owns a non-wrapping version and invalidates the region on
arrivals and rejections, enqueue/dequeue, handler completion, observed TTL expiry, forecast
observation/removal/reconfiguration, lifecycle transitions, acceleration
exceptions and recovery. A query-time clock regression invalidates the region;
version exhaustion disables it. Options are immutable after construction except
forecast configuration, which reinitializes the versioned state.

Each use is shadow-checked against reference PCAS at the original decision
timestamp, including all decision and diagnostic fields. The current worker
revalidates the region at the already-existing decision-completion sample before
dequeue, and uses the saved reference decision in both success and fallback.
A zero or regressed decision-completion sample fails the clock; a valid but
out-of-region sample invalidates the certificate. The separate post-removal
dequeue sample retains its regression check and authoritative TTL check. A
dequeue outside the region increments the temporal fallback counter; it does not
replace the already-authoritative reference decision. The decision-duration
telemetry ends before revalidation and excludes that work. No elapsed-time,
physical deadline, freshness, safety, WCET or speedup guarantee is claimed.
Normally a selected job is dequeued and invalidates the region immediately, so
cross-call reuse does not necessarily activate in ordinary worker operation.

Historically, an extra L3-only commit sample could change execution relative to
L0 even when the same-state decision was identical. In the captured deterministic
call-ordered clock fixture,
L0 dequeues before TTL and expires after its handler, while L3's additional
sample shifts dequeue past TTL and it expires before work. This is a functional
counterexample for that historical implementation, not a performance measurement.
The current correction instead uses the existing decision-completion sample for
validation and retains the separate reference dequeue sample, rather than using
one pre-removal sample for both purposes. Scripted tests now require matching
execution outcomes and clock-call counts, but do not prove equivalence for all
concurrent executions or physical clock behavior. See
[the functional correction record](MTS-L3-EXECUTION-PARITY-20270102.md).

The bounded replay tests vary both queued costs and jitter jointly, enumerate
logical query/commit points and both sides of selected-cost, TTL and defer
boundaries, and compare every decision/work field with `select_pcas`. A test
also submits an actual unforecast request and checks its rejection/accounting;
the replay version increment in that test is explicit, not automatic runtime
versioning. These finite tests are not an exhaustive proof over all integers or
an assertion that a logical interval is a physical scheduling guarantee.
The level switch cannot be combined with the older independent PCAS index flags.
In config.json those legacy flags record their explicitly supplied values; use
`mts_eq_level`, not those flags, to identify the effective MTS representation.
Invalid or unavailable periodic descriptors fall back to the reference index.
For MTS CLI levels L1-L3, descriptor allocation failure discards any partially
built descriptors and continues on the reference path; L3 certification is
disabled when the periodic representations cannot be built. The CLI emits
`mts_eq_descriptor_allocation_failure=reference_fallback` on stderr when this
occurs; the runtime's optional-allocation counter excludes this runner allocation.
Legacy PCAS index
flags retain their original descriptor-allocation failure behavior.

`--mts-eq-recovery on` enables lazy recovery at a forecast query. Jitter and
handler wall overrun invalidate the query cache and incremental index but retain
the immutable static table. Recovery requires trusted, currently valid forecast
metadata, all overdue arrivals observed, a ready reference tree, and a successful
descriptor rebuild. Rebuilt incremental entries are filtered against the live
reference-tree leaves, so removed forecasts are not restored. Failed allocation
or validation remains on the reference path. Mismatch, missing arrivals, and
metadata exceptions permanently block recovery for that forecast configuration;
they are not inferred to be safe merely because time passes. Recovery and the
certificate do not change the PCAS policy or make configured costs into bounds.
With recovery off, the pre-existing global latch is retained.

`--mts-eq-observe on` requires positional tracing `on`. Existing trace and
`result.csv` fields expose handler wall and worker-thread CPU intervals together;
`off` suppresses thread CPU samples while retaining wall tracing. Without the
flag, legacy trace behavior is unchanged. Endpoint sampling is not simultaneous:
wall is sampled before the CPU clock at each endpoint. CPU intervals may include
work outside the wall interval; they are not WCET or an isolated service cost.
Trace loss or missing CPU clocks means observations are incomplete, not zero.
The normalized config records the controls, and `mts_eq_counters` reports recovery
and total certificate activations when collection is complete, otherwise null.
`mts_eq_fast_boundary_hits` separately counts non-forced EDF certificates.
`mts_eq_temporal` retains fields for builds, uses, repeated-region hits,
invalidations, commit checks, commit reuses and commit fallbacks. These counter
values are not evidence of physical deadlines or performance gains.

The deterministic `mts_eq_tests` cover bounded certificate comparisons, a
single-job trace across levels, removed and pruned forecasts, overrun and jitter
recovery, allocation failure, absent arrivals and a persistent mismatch. They do
not exhaust all queues, freshness/TTL cases, faults, or interleavings. Existing
runtime differential and freshness tests supply additional baseline coverage.
`mts_eq_cli_tests` exercises each level through the actual CLI and bundle writer;
it is a functional check, not a timing comparison. No timing study is authorized
by these controls.
`mts_eq_temporal_live_tests` retains assertions for version changes and invalidation for
forecast observation, real admission and rejection, worker removal, TTL,
recovery, clock regression, version exhaustion and region endpoints. Controlled
clock cases cover temporal boundaries, clock failures, expiry, and reference
execution parity under identical scripted calls. The current-runtime test covers
the active capability-gated path. Finite logical-clock tests
do not establish timing or concurrency properties for every interleaving.
