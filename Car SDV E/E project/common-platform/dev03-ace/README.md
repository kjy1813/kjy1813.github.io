# DEV03 ACE development prototype

This unreviewed module does not modify the baseline validator. It has no
measured performance claim. `RouteBridge` accepts validated
`MappingSolverInput` and indexed candidates. The CFGR multi search can opt in
to this path with `CfgrMultiSearchLimits::ace_validation_enabled` or
`--cfgr-ace`; the default remains off. `--cfgr-ace-adaptive` enables the
closure threshold, and `--cfgr-ace-no-fusion` selects the unfused delta loop.
The existing CFGR incremental objective switch is independent of ACE.

`RouteEngine` owns its model and uses the original validator for model and
mapping-shape validation. The version-2 constraint IR is a coarse dependency
index with typed resource read/write sets for CPU, memory, bandwidth, routing, affinity, relation, scenario,
deadline and objective groups. Its closure conservatively includes all edges
incident to changed functions, all changed routes and all affected groups.
Unknown dependency indices close over every group, edge and resource. The
group/resource closure propagates writes to readers to a fixed point; resource
types are global rather than per-node or per-scenario. Group entries remain
dependency metadata, not independently executable constraint implementations.

For a valid model and route-valid candidate, with a checked upper bound on
the sum of all edge traffic in each scenario, the engine subtracts old and
adds new contributions on affected routes. It retains exact scenario/link
loads, including shared links. By default, if assignments change, it recomputes
non-link feasibility issues using the original feasibility implementation on a
model with no edges, then merges bandwidth issues in original order. When any
non-link control is enabled, ordered affinity, relation and deadline issue slots
and node/scenario CPU and memory loads are maintained transactionally instead.
Each disabled group is recomputed from scratch within that bounded non-link
implementation; enabled groups update only affected functions or relations.
The renderer preserves the reference issue order and fields.
Model changes require a new engine. Input ownership prevents external mutation
from invalidating the compiled state. Candidate route shape is checked by the
original mapping-shape validator before a delta is attempted.

Invalid models, invalid mapping shapes, uninitialized or invalid committed
state, disabled incrementality, an adaptive full decision, and traffic sums
that might overflow all use the original full validator. With non-link controls
enabled, the compiler also requires that total memory and the sum of each
function's maximum CPU contribution per scenario fit uint64 and the
scenario/function/node table have at most 1,000,000 entries; otherwise the
entire candidate uses full validation. These conservative guards may fall back
even when a particular placement itself does not overflow. Missing/overflowing
model arithmetic remains the validator's ordered result. Adaptive planning
uses an unmeasured half-of-edges closure threshold; fusion switches the
scenario-outer and edge-outer delta loop orders independently. New evaluations
replace pending transactions; commit publishes and rollback discards them.
The bridge rejects invalid input and invalid candidate indices separately;
every indexed evaluation first discards any pending candidate, including on
rejection. `commit_verified()` runs the original full validator and commits
only a feasible pending candidate; a failed verification discards it. The
plain `commit()` still permits infeasible candidates.

The independent opt-in CFGR switches are `--cfgr-ace-cpu`,
`--cfgr-ace-memory`, `--cfgr-ace-affinity`, `--cfgr-ace-relations` and
`--cfgr-ace-deadline`; all require `--cfgr-ace` and default off. `ace_nonlink`
reports flags, incremental/full-fallback calls, changed functions, and the
number of functions or relation groups actually recalculated for each group.
Full-fallback reasons distinguish invalid model, route numeric bound, non-link
numeric/resource bound, candidate shape, unavailable prior state, and policy.
CPU and deadline function counts include all scenarios per counted function.
Initialization and full fallback work are not included in those recalculation
counters. These are logical work counts, not time or performance measurements.

The bridge's optional pending objective calls the existing full objective
implementation, including full validation. It is not incremental. Bridge-level full revalidation is opt-in via
`commit_verified()`, not automatic for plain `commit()`. CFGR public entry
points always perform fresh full incumbent validation. CFGR uses the existing
transactional objective delta implementation when it is enabled and initialized,
and the full indexed objective otherwise. ACE reports initialization,
incremental/full evaluation, selection, rollback and objective counters in
the result and opt-in CLI output. If candidate caching or either existing
partial-validation arm is enabled, the ACE path is unavailable for that pass
and the existing implementation runs; `ace_unavailable_passes` records this.
There is no local-search integration or generalized executable constraint IR.
The bounded synthetic observations and their limitations are in [RESULTS.md](RESULTS.md);
they do not establish a causal or general speedup. The earlier 1,296-row DEV03
campaign used the preceding source snapshot and does not measure this non-link
implementation. The older `Engine` remains a separate
restricted CPU-only path. No safety, schedulability or hardware claim follows.

From this directory, with CMake, Ninja and a C++17 compiler available:

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/dev03_bridge_tests
```

Tests include exact ordered-report differential checks, exhaustive tiny CPU
and route combinations, an independent shared-link count oracle, rollback,
invalid and overflow fallback, both fusion modes, and real diversified solver
fixture candidates at F8, F16 and F32. This is not exhaustive over all models
or routes. The fixture runs are functional tests, not performance experiments.
The non-link tests include all 31 nonempty control combinations, exhaustive
small assignment transitions, randomized valid models, overflow fallback and
uint64-boundary cases, and commit/rollback sequences.
