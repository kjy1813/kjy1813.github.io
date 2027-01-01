# DEV03 bounded development observations

These are synthetic, single-host development observations, not safety,
real-time, optimality, holdout, production or general-performance claims.
Independent audits parsed retained records; they did not rerun the campaigns or
independently validate all solver arithmetic. Raw records remain private.

## Non-link successor

The 1,920 planned attempts matched the manifest; retained same-binary replay
records matched feasibility and four objective fields for 1,920 candidates.
The 192-case pre-timing gate covered 24 inputs and eight arms, with matching
reported candidates, status, objectives, work and validator replay. This replay
uses the production validator, not an independent full-matrix oracle. An
independent finite arithmetic oracle covers only small fixtures. The retained
logs show four selected main tests and four standalone tests passing, not the
entire registered suite.

For work-matched rows, medians of 40 paired process-wall ratios per size were
0.749, 0.711 and 0.610 for route-only ACE versus input-validation reuse at
F8, F16 and F32. Each pair matched reported candidate, status, objective and
logical work counters; identical counters do not prove identical physical work.
Five repeats share only two seeds. Any enabled non-link flag also switches the
non-link implementation path; no compiled-path all-flags-off control exists.
Individual component attribution is therefore not supported. The all-flags
versus reuse calculation was post-timing; it combines implementation changes.

Of 960 wall-regime attempts, 164 were internally labelled verified within the
100 ms limit. All 164 externally measured process durations exceeded 100 ms
(104.724 to 108.170 ms). Internal and external clocks have different boundaries;
neither establishes an external deadline guarantee. The other 796 were verified
after the internal limit. The wall regime does not match the work regime.

The fixture has one direct route per endpoint pair, empty affinity interfaces
and zones, and loose memory and deadline constraints. No independent optimum or
gap, first-feasible or first-best time, per-validator timings, allocation or
RSS measurements are available. Correctness runs preceded timing; clock,
thermal, affinity, supervision and interference controls were incomplete.

## Earlier ACE study and warning

The earlier 1,296-attempt ACE campaign used an earlier source snapshot, not
the non-link successor. Its independent retained-record audit found 1,296 replay
matches; its 324-case matrix gate was separately recorded rather than enforced
by the campaign binding. ACE versus reuse was analyzed post-hoc. Neither that
contrast nor ACE versus baseline isolates an ACE component: the latter also
includes input-validation reuse. The coarse dependency IR is not a generalized
executable constraint IR.

An earlier strict Release build failed with anonymous GCC maybe-uninitialized
diagnostics; an intermediate study allowed that warning to be nonfatal. The later
fixture rewrite passed a strict Release build, and four serialized fixture
variants matched before and after. The original warning's root cause remains
unknown: neither a false positive nor absence of undefined behavior was proven.
One redundant successor gate retry failed before running rows because its
manifest existed. Local content bindings are not independent timestamps, clean
commit attestations, or proof of complete build provenance.
