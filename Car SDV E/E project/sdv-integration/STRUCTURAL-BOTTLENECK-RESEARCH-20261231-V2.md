# PCAS and CFGR structural profiling and research directions: V2

Status: **instrumented synthetic diagnostics, proposed designs only**. V1,
R19, P07 and DEV01 are preserved. No offline scheduler, prefix cache, validation
reuse or other new optimization algorithm was implemented. Diagnostic source,
raw run records and versioned analyses are retained in separate private V2/V3
packets. These results are not production, safety, WCET, hard-real-time,
scientific novelty or statistical-generalization claims.

## 1. PCAS: actual runtime phase scopes

A separate `SDV_PHASE_PROFILE` build wraps existing operations in nested
monotonic wall-clock scopes. The default build compiles scopes out. A scope's
exclusive time subtracts its direct children's inclusive time. Counters are
process-global, nesting is thread-local, and telemetry is a separate root.
Atomic updates, timestamps and first-use registration perturb execution; child
exit bookkeeping can appear in parent residuals. Thus the following is an
**instrumented wall-time distribution, not native exclusive algorithm cost**.

In three serial ABBA blocks of one fixed three-task synthetic CPU workload,
six profile-on runs produced 1,440 selected decisions. All 12 runs exited zero,
conserved 240 jobs each, had zero trace/dispatch loss, retained identical live
selection order and emitted fast-path actions for all decisions. All artifact
hashes matched. For each on-run the sum of exclusive decision-tree phases
equalled the inclusive dispatch-root time; no scope reported invalid time.

| Exclusive measured scope | Pooled ns / 1,440 decisions | Share of instrumented dispatch |
|---|---:|---:|
| Dispatch residual, including observer bookkeeping | 988.9 | 26.93% |
| TTL/ready-queue scan | 194.8 | 5.30% |
| Ready-candidate vector materialization | 247.3 | 6.73% |
| Future-release/forecast index lookup | 997.4 | 27.16% |
| Policy residual, including observer bookkeeping | 642.7 | 17.50% |
| EDF baseline lookup | 108.6 | 2.96% |
| Forced-defer scan | 115.7 | 3.15% |
| Forecast preparation, excluding nested risk | 304.2 | 8.28% |
| Guarded risk calculation | 73.1 | 1.99% |
| Future simulation | not entered | 0 observed calls |

The pooled root was 5,288,964 ns, or 3,672.9 ns/decision. Dispatch telemetry
was separately observed for 2,886 events at 3,641,613 ns total; trace recording
for 5,760 events at 9,144,428 ns total. These include idle/admission/lifecycle
events and can overlap in time; do not add either to the decision-root total.
The median of three paired block ratios of profile-on to profile-off **mean
decision duration** was 1.9816 (block ratios 2.4521, 1.5301, 1.9816). This is
the observed perturbation in this one workload, not a fixed correction factor.
The high overhead prevents a reliable ranking of native sub-microsecond phases.

The same-state direct selector differential matched all 13,461 original output
records with profiling on/off. A separate fixed synthetic threat state produced
50,000 WAIT decisions and no EDF selection per process, with a completed
baseline prediction on each. Across six profile-on runs, 300,000 decisions
entered 900,000 simulation scopes; simulation accounted for 40.27% of the
instrumented **policy root**, not the live dispatch root. The median process
on/off ratio was 2.7172 across three ABBA blocks. WAIT is a deferral, not an
alternative job selection. These states are not reconstructed R19 queue states.

R19 itself remains the stronger workload-specific activation observation:
52,023/56,160 EDF-fast-path decisions, two decisions with completed baseline
simulation, both retaining EDF, and no selected alternative or WAIT. The
recorded decision-duration sum for all five fallback decisions was 30,944 ns
out of 98,466,369 ns. If simulation were removed while every other component
and result stayed fixed, the **conditional measured-work bound** for this
packet is at most 0.03143% of that recorded decision-time sum. This is not a
bound for other workloads or on end-to-end application latency.

## 2. CFGR: repeated validation and candidates

The existing F=16/seed-1103/group-four diagnostic reported 20,140 calls to
`validate_mapping`. Its call graph and separate linker-wrapped observer resolve
the observed paths as follows:

| Observed call context | Calls per run | Meaning |
|---|---:|---|
| Before candidate work, search/pass input checks | 4 | `validate_mapping(problem,{})` via solver-input validation |
| Inside candidate creation, solver-input checks | 10,068 | Same immutable model rechecked for each candidate |
| Inside candidate creation, populated mapping | 10,068 | Full candidate mapping validation |
| Separately identifiable objective/final/other calls | 0 | None observed through these call sites; not a global guarantee |

The objective still executes; zero refers only to independently identifiable
additional calls to `validate_mapping`. The empty-mapping subcall is only part
of `validate_mapping_solver_input`, not the whole input validator. Profiling
wrappers are serial, non-reentrant diagnostics, not production instrumentation.

Across six wrapped runs in three serial ABBA blocks, every run retained the
same normalized solver output and 10,068 route-candidate evaluations. Exact
assignment-plus-route vector equality identified 2,396 **repeat occurrences**
and 7,672 distinct keys, i.e. 23.798% repeat occurrences. It does not establish
that cached results can safely replace the evaluations under changed state,
budgets, feedback or deadlines.

| Instrumented region / solver wall | Median of six per-run percentages |
|---|---:|
| Candidate-context `validate_mapping(problem,{})`, all candidates | 28.59% |
| Empty- and populated-mapping validations on repeated occurrences | 15.22% |
| All wrapped `validate_mapping` calls | 64.24% |

The first two categories overlap and must not be added. For repeats, median
per-run sum of the two wrapped validations was approximately 304.17 ms.
The median instrumented solver wall was about 2,000.23 ms. The on/off solver
wall ratios across three blocks were 0.9994, 1.0069 and 1.0083; this small
sample does not establish an exact or transferable observer cost. The wrapped
times include profiling overhead and exclude other input-validator work.

For a deliberately idealized scenario that eliminates exactly the measured
candidate-context empty-mapping calls at zero replacement cost and changes
nothing else, 28.59% corresponds to `1/(1-0.2859) = 1.40x`; for the two
validation regions on repeated occurrences, 15.22% corresponds to about 1.18x.
These are **conditional arithmetic references**, not measured, achievable or
universal upper bounds. Full candidate skipping could affect different work,
while correctness, lookup, memory, invalidation and altered search paths can
erase the apparent saving.

Separate small functional fixtures observed seven infeasible candidates in the
`infeasible` fixture and ten of fourteen candidates in `constraints`. Candidate
prevalence among those infeasible candidates was respectively colocation 3/7
and 6/10, separation 5/7 and 7/10, failure-domain 2/7 and 3/10; codes can
co-occur. A corrected successor observer found a previously seen
`(issue-code, subject, scenario)` signature in 6/7 and 9/10 infeasible
candidates. Missing scenario IDs were normalized to an empty string, and this
signature is not equality of complete dependency footprints. `tradeoff`
had zero infeasible candidates, so its repeated-failure fraction is N/A.

The F=16 repeat-key set contains 7,672 keys each with 16 assignment and 15
route indices. Assuming eight bytes per index, the raw index-element payload
alone is `7,672*31*8 = 1,902,656` bytes, approximately 1.81 MiB. Tree nodes,
two vector objects, allocation overhead, capacity slack and cached results
are excluded; this is not measured RSS. Hashing a complete key requires reading
at least 31 indices: 312,108 index reads for 10,068 lookups, before hash mixing,
collision-safe comparisons, insertions and invalidation. A different encoding
or prefix representation changes those costs.

## 3. Proposed offline/static PCAS core: not implemented

The static input can include periods, relative deadlines, known phases and
dependency edges. Compile a versioned invariant core of release/dependency
metadata or a bounded dispatch representation, while retaining online checks
for queue contents, actual release, TTL, forecast age/confidence, resource
state, overruns and unmodeled arrivals. An exception must explicitly choose an
equivalent dynamic fallback or a separately specified bounded behavior. A table
match alone does not prove that the current ready set or PCAS loss decision is
the same; all edge cases and same-state EDF/PCAS results require differential
tests before deployment.

For the particular R19-style example with three tasks of period 6 ms and phases
0/1/2 ms, a pure release-pattern table has three entries per 6 ms. At an
assumed 16 bytes per entry this is 48 bytes of raw table payload, excluding
dependencies, guard/exception metadata, alignment and state. It is not a
measured implementation or proof of an executable schedule. More generally,
with hyperperiod `H=lcm(T_i)`, the uncompressed event count is
`sum(H/T_i)` and payload is that count times entry size. As an artificial
counterexample, periods 997, 991 and 983 have `H=971,230,541` time units and
2,942,231 release entries, or about 47.1 MB at 16 bytes each. Variants,
dependency data and exception handling add further memory and computation.

Static tables and cyclic executives are established ([Baker and Shaw](https://doi.org/10.1007/BF02341919));
offline dependent-task schedules are established ([Baro et al.](https://doi.org/10.1145/2245276.2232071));
and partial evaluation with runtime predicates already appears in compiled
event simulation ([French et al.](https://doi.org/10.1145/217474.217522)).
The possible contribution is not static precomputation itself but a precisely
specified and tested invariant-core/exception boundary for this runtime, with
explicit fallback, memory budget, observer-free timing and limitations.
Novelty and speedup remain unproved.

## 4. Proposed CFGR prefix validation: not implemented

Represent a partial placement/route prefix with immutable model/configuration
identity, ordered decisions, per-scenario node and link aggregates, constraint
dependencies, and a separate versioned objective/bound state. A reusable entry
is permitted only when every observed **and absence-sensitive** dependency has
the same version and the unassigned universe and validator phase semantics are
unchanged. A hash match must be verified against exact identity. If any
dependency, version or completeness is unknown, discard the entry and use the
existing full validator. Partial capacity tests may reject only when their
monotonicity and missing-contribution assumptions are proved.

Conservative invalidation requirements include:

1. A function assignment change invalidates its affinity/deadline checks;
   CPU/RAM aggregates on both old and new nodes in every affected scenario;
   all relations containing that function; incident edge endpoint and route
   compatibility; associated objective contributions and derived bounds.
2. A route change invalidates that edge's endpoint, link sequence and path
   checks; per-scenario bandwidth aggregates on **all old and new links**;
   every dependent flow, capacity check, traffic objective and bound. Both
   additions and removals matter, including newly entering contributors.
3. Changes to capacities, demands, scenarios, periods, deadlines, affinity,
   relation membership, failure domains, route candidates, objective weights,
   scales or global constraints invalidate their complete reverse dependency
   closure. If dependency tracking is incomplete, increment a global epoch and
   invalidate all affected cached state rather than guessing locality.
4. Learned failure explanations, graph ordering, incumbent state, objective
   bounds and tie/feedback data have distinct semantics. A feasible prefix does
   not prove an old best bound is valid; preserve search ordering, logical
   budgets and observable feedback or explicitly evaluate a different policy.

For `N` lookups, hit fraction `h`, recomputation cost `C`, lookup/identity cost
`L`, validation/invalidation cost `I` and memory/maintenance cost `M`, a rough
break-even condition is `N*h*C > N*L + I + M`. Per changed function, the
necessary updates scale with its incident dependencies and old/new resources;
per changed route, with old/new link incidences across affected scenarios.
Global constraints can make the affected set the entire model. Exact constants
and prefix hit rates were not measured, and the full-key duplicate rate above
is not automatically a prefix hit rate.

Incremental propagation is prior art ([Schulte and Stuckey](https://arxiv.org/abs/cs/0611009)),
as are persistent versions and structural sharing ([Driscoll et al.](https://www.cs.cmu.edu/~sleator/papers/Persistence.htm))
and dependency-directed self-adjustment ([Acar et al.](https://doi.org/10.1145/1147955.1147965)).
A defensible contribution would require this mapping model's complete typed
dependency closure, exact fallback, correctness evidence and measured
break-even conditions, not a claim that prefix caching itself is new.

## 5. Verification gaps and status

Both profile-on/off Release builds succeeded. Their safe CTest sets passed
32/32; the separate build-provenance integration test was excluded. The direct
selector differential matched 13,461 cases. Three nested/sibling/early-return
scopes and two-thread stack isolation were tested; invalid-clock injection and
persistent-process/multiple-runtime aggregation remain untested. The phase
observer's counters are process-global and the diagnostic assumes one isolated
run per process. The CFGR linker observers assume serial, non-reentrant calls;
V4 does not independently count each intercepted validator category, but V2
reconciled 10,068 candidate calls and the solver count on the same fixture.

Power, thermal state, complete host exclusivity, complete binary dependency
closure, realistic workload generalization and independent reviewer approval
remain unestablished. The profile runs do not establish production behavior or
guaranteed upper bounds. R19/DEV01 outputs and V1 reports were not modified.
