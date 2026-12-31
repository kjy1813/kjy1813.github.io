# Common testbed — AGX Orin First

Decision: [ADR-0002](../docs/adr/0002-agx-orin-first.md) (2026-12-11). **AGX Orin is the sole required execution and performance platform for M0–M4 core work.** No other board is a prerequisite for a valid P1/P2 technical result. Platform and connected peripherals must be confirmed during AGX-01.

## Stage 1 — Mandatory, one physical AGX Orin

| Component | Target | Function | Evidence class |
|---|---|---|---|
| Central services, P2 runtime | AGX Orin Linux | versioned service framework, scheduling, AI workload | Real single-host software measurements |
| Virtual ECU/Zone A/Zone B | Separate AGX processes / optional Linux namespaces | vehicle signals, logical gateways, injected latency/fault | Emulated ECU/topology, not separate ECU hardware |
| Logical CAN | SocketCAN vcan if configured | frame/DBC flow and protocol correctness | Functional simulation, **not physical bus latency** |
| Local transport | IPC or localhost UDP/TCP, as configured | service dispatch and gateways | Single-host software path |
| Test generator/collector | AGX processes | deterministic workload and repeatable metrics | Single-host test traces |
| P1 architecture optimizer | AGX CPU | function mapping under modeled node/link constraints | Model output + any measured AGX costs |

```mermaid
flowchart TD
  subgraph J[One AGX Orin - primary platform]
    S[Central service / P2 runtime]
    G1[Virtual Zone A / vECU 1]
    G2[Virtual Zone B / vECU 2]
    T[Test runner / workload / metrics]
    A[P1 mapping optimizer]
    S <-->|local IPC / virtual network| G1
    S <-->|local IPC / virtual network| G2
    T --> S
    A --> G1
    A --> G2
  end
```

All logical zones share the same physical CPU, OS, power source and many memory resources. Process crashes and namespace isolation do not demonstrate independence of failure domains; OS/power failures affect all local zones. Zonal network behavior must remain labelled as a **modeled or emulated** result until multiple physical nodes are added.

## Stage 2 — Optional, MCU + RTOS / physical CAN

Add STM32 or equivalent, compatible CAN/CAN FD transceiver/termination, and isolated bench equipment only if physical bus behavior, true local control independence or RTOS deadlines materially improve evidence. Confirm board transceiver pinouts and interface compatibility. Measure physically; don't equate vcan and CAN physical arbitration. Design a synthetic actuator/plant only; never attach a real vehicle.

## Stage 3 — Optional, Orin Nano as physical Zone Gateway

Add Orin Nano and isolated Ethernet switch/links after AGX-only benchmarks are stable and a distinct physical zone is justified. Re-validate middleware contracts, independent failure behavior, clock sync/uncertainty and actual inter-node metrics. Nano presence does not automatically make a safety-certified architecture.

## Stage 4 — Optional PC / other hosts

PC is optional for high-volume simulated scenarios, independent CI or multi-platform portability checks. Do not transfer PC latency numbers onto AGX claims. Run baseline and improved system on each platform before claiming improvement.

## Hardware inventory / environment contract (AGX-01)
Capture board/revision; OS and kernel; JetPack/L4T; C/C++ compiler, CMake, Python, CUDA, TensorRT and Docker versions where installed; clock and power mode, thermal state; CPU topology; Ethernet and CAN interface state; development permissions. Verify actual drivers before promising physical CAN. Freeze versioned manifest and benchmark settings.

## Synthetic Signal Catalogue and interfaces
Use the versioned [CP-02 Signal Catalogue](CP-02-CONTRACT-PROPOSAL.md): explicit value data type, SI unit, valid range, coordinate frame where applicable, meaning, source, uint64 sequence, validity/reason, schema version and CLOCK_MONOTONIC timestamp in ns. Initial catalogue values are synthetic fixture bounds only; no production identifiers or real actuators. Separate signal freshness from job deadline and TTL. Signal/service mapping and synthetic DBC/CAN IDs are versioned config, not OEM identifiers. Start with local service transport; vSomeIP and ROS2/DDS remain optional pending need and dependency review.

## Initial synthetic workload (owner-approved periods; bench-only)

| Task | Period ms | Initial relative deadline ms | Initial phase offset ms | Criticality (bench label only) |
|---|---:|---:|---:|---|
| Simulated control | 10 | 10 | 0 | High |
| Health | 20 | 20 | 0 | High |
| AI/ADAS synthetic | 33 | 33 | 0 | Medium |
| Body | 50 | 50 | 0 | Medium |
| Telemetry | 100 | 100 | 0 | Low |
| Logging | 500 | 500 | 0 | Low |

Initial D=T and zero phase offset are owner-approved starting settings. The contract also supports 0<D<T and configurable per-task phase offset; those values remain explicit scenario variables. Initial scenario profiles are Steady, Perception Burst and Logging Burst; Parking-like, Service Failure and Idle are later extensions. Record partition, RNG algorithm/version (`std::mt19937_64`) and uint64 seed per run. Payload and virtual ECU capacity are synthetic experiment variables; CPU/GPU execution costs are calibrated on AGX after baseline. Bench labels are not OEM requirements or ASIL assignments. No real actuator is connected.

## R-01 release/accounting core — prototype

The R-01 core in `include/cp02/workload.hpp` and `src/workload.cpp` generates run-scoped phase-offset releases, validates `0 < relative_deadline <= period` and TTL overflow, checks reason/timestamp consistency for all five terminal outcomes, and computes unique-job deadline misses separately from conserved outcome counts. The two test drivers cover the preserved behavior and negative contract cases.

The EE-02 v0.1 candidate-mapping validator in `include/ee/mapping.hpp` and `src/mapping_*.cpp` checks a supplied mapping for model validity, exact assignments, affinity, CPU/RAM capacity, relation constraints, explicit directed edge routes and scenario bandwidth. EE-03 adds a public ppm cost evaluator, per-node/scenario CPU, per-node RAM, per-link/scenario traffic, per-edge logical/inter-node/routed traffic, per-scenario headroom, a manual wrapper, two deterministic greedy candidates and a caller-capped tiny exhaustive oracle without solver dependencies. Greedy and exhaustive APIs require an explicit global canonical-path exploration bound; results report inspected-link steps and whether that bound truncated the search. All generated candidates use the validator as authority. Greedy failure and any capped search are not global infeasibility. Exact units, overflow/UNKNOWN behavior, objective/routing/search semantics and synthetic fixtures are in [the mapping baseline contract](../ee-architecture/MAPPING-BASELINES.md).

R-04 adds a separate optional [finite-route general MILP adapter](../ee-architecture/GENERAL-MAPPING-MILP.md). Typed C++ callers supply arbitrary small `MappingProblem` values, explicit endpoint-specific route candidates, scenario weights, objective weights and fixed scales. The SciPy model covers assignment, affinity, deadline, scenario CPU, RAM, relation, directed routing and link-capacity constraints; every incumbent is reconstructed and accepted only by the actual C++ validator. Solver status, configured limit/gap, lower bound, MIP gap and feasible incumbent are separate fields. Exact candidate-route optimality additionally requires zero reported gap and exact agreement between the reduced SciPy objective and C++ rational numerator; positive-gap, unproven and inconsistent solver states remain distinct. Hard coefficients and C++ objective intermediates are range-checked independently of zero objective weights. Optimality or infeasibility applies only to the supplied finite candidate routes and is never a full routing-space claim. The original four-part lexicographic objective remains unchanged.

`generate_releases` accepts at most `max_generated_releases` (1,000,000) per call. It checks the final scheduled release, deadline, and optional TTL for `uint64_t` overflow before reserving the output vector; oversized or out-of-range requests return a `ContractError` without materializing the schedule.

Local CLI run IDs are limited to 128 ASCII bytes, must begin with an alphanumeric character, and may then contain alphanumerics, `-` or `_`; this keeps CSV rows literal and bounds per-release copies.

With the working directory set to `common-platform/`, the standalone check remains available:

```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I include src/workload.cpp tests/workload_tests.cpp -o workload_tests
./workload_tests
rm workload_tests
```

The workspace-local CMake/CTest path builds the R-01 and E/E libraries, test drivers and mapping CLIs without a system install:

```sh
TOOLS_ROOT="$(realpath ../../../..)/.tools/root/usr"
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" cmake -S . -B /tmp/zonal-sdv-r01-build -G Ninja
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" cmake --build /tmp/zonal-sdv-r01-build
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ctest --test-dir /tmp/zonal-sdv-r01-build --output-on-failure
```

The environment prefixes apply only to each command; they do not change persistent PATH or system packages.

The small deterministic placement fixture can be run after the build:

```sh
/tmp/zonal-sdv-r01-build/mapping_benchmark > mapping-results.jsonl
```

The JSONL records contain metadata, matched topology resources, candidate status, validation status, actual assignments/routes, the fixed lexicographic ppm cost, raw detailed metrics, search bounds and observed per-call host elapsed nanoseconds. Build metadata regenerates before each benchmark target build and reports the current Git `HEAD` plus `-dirty` when tracked, staged or untracked files under the `common-platform` source tree differ; it reports `unknown` when Git or either query is unavailable. The emitted `source_revision_capture` and `source_revision_scope` fields make that build-time capture and source-tree-only limit explicit. The fixture uses no RNG and emits `seed: null`. Its five-node Distributed/Domain/Zonal models each contain the same four functions and three scenarios, two allowed nodes per function, 4,000,000 total microcores, 1,000 modeled RAM bytes, eight directed links and 1,600,000 aggregate modeled link bytes/s. Topology descriptions and caveats are emitted with the data.

These are host correctness tests and modeled placement records, not an integrated Virtual ECU or controlled performance run. The CLI timing fields are single-call observations, not timing comparisons. The EE-03 bounded path-search regression is a functional work-limit check. No AGX performance comparison was run. Contract-approved directions are implemented incrementally; workload values and measured timing uncertainty remain experiment inputs or unmeasured.

The standalone `mapping_path_compare` correctness/performance-data driver compares the current bounded greedy BFS with an explicitly labeled, verbatim copy of `canonical_paths` from immutable source commit `0d66168d8acc9e0388e8987b454da70905ad1b87`. It supports seeded sparse, dense equal-hop-tie and unreachable fixtures, configurable fixture size, explicit reference path/guard-step/BFS-step limits and either method order:

The bridge also exposes the bounded from-input CFGR multi prototype as an opt-in mode. This is a correctness and budget surface, not a performance experiment or global-optimality claim:

```sh
./build-cycle-trap/mapping_solver_bridge --fixture tradeoff --objective nominal \
  --cfgr-multi --max-cfgr-function-groups 128 \
  --max-cfgr-assignment-candidates 256 \
  --max-cfgr-route-candidate-evaluations 256 --max-cfgr-group-size 2 \
  --cfgr-conflict-guidance structural --cfgr-no-incremental-objective
```

`--cfgr-conflict-guidance validation-and-structural` is the default combined graph; `validation-only` emits validation-issue edges without structural adjacency; `structural` emits generic structural adjacency without validation-issue edges; and `off` disables both. The shipped alias `validation` means `validation-and-structural`. `--cfgr-incremental-objective` and `--cfgr-no-incremental-objective` are mutually exclusive objective-path switches. Assignment, route, function-group and wall-time limits are emitted in the standard JSON record and are invocation-global across from-input iterations. Holdout optimization remains rejected; no CFGR record claims global optimality.

`--cfgr-reuse-input-validation` independently opts into a private immutable input snapshot per CFGR pass. Its solver-input validation is reused for that pass's physical candidate evaluations. The snapshot is discarded at pass exit and is not shared across inputs or passes. The JSON fields `solver_input_validation_calls` and `solver_input_validation_reuses` count physical solver-input validations and reuses within CFGR passes, respectively; they do not count other bridge work or populated mapping validations.

`--cfgr-candidate-cache-capacity N` independently enables an invocation-local FIFO exact candidate cache when N is positive; zero is the default and disables it. The cache owns an immutable input copy and retains complete candidate results under exact assignment and route vectors across passes. Misses use the configured validation path; hits replay the complete result and still consume a logical route-evaluation budget. JSON reports hits, misses, evictions, peak entries and `candidate_mapping_validation_calls`. The capacity bounds entries, not allocated bytes or RSS. Snapshot copying, instrumentation, cache work and altered execution time can affect a binding wall limit; no speedup is implied.

`--cfgr-adaptive-partial-validation` independently enables a restricted model-phase reuse path, not incremental feasibility propagation. On a successfully validated immutable input snapshot it may skip only the candidate's model phase, while running the same shape and all feasibility checks in their original order. A structurally feasible result is rechecked by the full validator before objective evaluation. The per-pass work heuristic selects partial only when the model's function, node, edge, link, scenario and relation counts total more than eight and the route-evaluation budget is at least three; otherwise every physical candidate uses full validation. This is an uncalibrated work estimate, not a timing guarantee. JSON counts `partial_validation_calls`, full-path `partial_validation_fallbacks` and `partial_final_verification_calls`. Exact-cache hits bypass both paths and still consume logical budget. No resource aggregates, relation checks or candidate results are partially reused; changed inputs require a new snapshot.

`--cfgr-dependency-partial-validation` enables a separate one-function CPU-dependency path; the model-phase switch above is not this path. It supports a validated immutable model with one scenario, no edges or relations, zero function memory, no interface or zone requirements, no execution-deadline violations on any allowed node, at least five functions, at most 65,536 function-node matrix entries and CPU totals proved not to overflow. The seed and changed assignments must use allowed nodes. It stores seed CPU contributions, and for a candidate differing from the seed at exactly one function updates the old and new node loads and emits CPU-capacity issues in node order. Other changes, unsupported models and estimated work that is not lower use full candidate validation. The work estimator compares `functions + 2*nodes + 2 + ceil(functions*nodes/route_budget)` with `2*functions + 2*nodes`; it is an uncalibrated operation proxy, not measured cost. When both partial switches are set, dependency validation takes precedence and its unsupported cases use full validation. Cache hits do not count as dependency validation. JSON exposes `dependency_partial_validation_calls` and `dependency_partial_fallbacks` separately.

Every incumbent returned by either public CFGR multi-search API is freshly checked by `validate_mapping` after search, including incumbents returned on a search limit or from a cache hit. Optimized invocations own an immutable input copy at the public boundary; search snapshots and final verification use that copy's contents, not later changes to the caller's input. `final_incumbent_validation_calls`, `final_incumbent_validation_passed` and `final_incumbent_validation_report` describe that check. A failed check returns `final_validation_failed`, preserves the complete ordered report and clears the candidate, indices and winning metadata. Feasible dependency candidates are also fully validated before objective evaluation.

`wall_elapsed_ns` and `wall_time_limit_reached` retain their search-only meaning, except that `wall_time_limit_reached` is also true when the pre-search deadline check stops the invocation. `pre_search_elapsed_ns` measures public-wrapper preparation, including the owned-input copy and, for the single-pass API, cache construction. The measured duration is subtracted from the invocation wall allowance before search; when it is at or above the allowance, search does not start and the result is `search_limit_reached` with no candidate. From-input cache and seed initialization are charged within the subsequent search interval. Logical candidate budgets are unchanged.

`total_elapsed_ns` uses a separate monotonic clock from public API entry through finalization, including owned-input copying, cache teardown and final verification; `final_validation_elapsed_ns` measures the finalization interval when an incumbent exists. Both exclude subsequent return teardown, JSON output and process exit. `total_time_limit_reached` compares total elapsed against the original wall budget, and `candidate_availability` is `no_candidate`, `verified_within_limit`, `verified_after_limit` or `final_validation_failed`. A verified candidate remains visible after the total limit and the search status is not relabelled; consumers requiring an on-time candidate must check availability. Finalization does not consume a logical candidate budget and may finish after the cooperative wall limit. The CLI exit code continues to reflect search status, not this separate availability classification.

If the bridge's end-to-end budget is already exhausted before the algorithm starts, no solver-total interval exists: the CLI emits `pre_search_elapsed_ns: null`, `total_elapsed_ns: null` and `total_time_limit_reached: null`, `candidate_availability: "no_candidate"`, and a nonzero exit. The separate `timing` object reports `budget_exhausted_before_algorithm` and process-to-record elapsed; it is not the solver-total interval. Search status remains `search_limit_reached`.

For direct API calls, supplied `wall_clock_ns` and `overall_clock_ns` callbacks must each return nondecreasing nanosecond values without wraparound during the invocation, use a consistent epoch within that callback, and not throw. Their epochs may differ, but their durations must advance at the same nanosecond rate: the overall-clock preparation duration is subtracted from an allowance subsequently enforced using the search clock. The default callbacks both use `steady_clock`. Callers must keep the seed and its assignment vector stable throughout the call, including during callbacks, and must not mutate input concurrently with reading or snapshot creation. Without an owned-input optimization, the input must remain stable for the entire call. A search status describes search termination; it is not a substitute for verified-candidate availability or bridge end-to-end status.

`candidate_cache_lookups` counts exact key probes; `candidate_cache_inserts` counts admitted misses; `candidate_cache_evictions` counts FIFO removals. `candidate_cache_create_calls` and `candidate_cache_destroy_calls` count the enabled invocation-local cache's construction and explicit destruction, including normal early error/limit returns; `candidate_cache_destroyed_entries` counts entries still present immediately before destruction. No cache survives the invocation or crosses model versions. Exceptions that prevent a result from being returned have no lifecycle record.

The standalone functional driver `cfgr_finite_correctness` exercises fixed synthetic inputs only; it is not a benchmark or a proof beyond those finite sets. `tests/cfgr_finite_oracle.hpp` independently constructs fixtures and calculates CPU ceilings, affinity, capacity and separation/link issues in order, scenario peaks, routed traffic, and nominal/robust objectives without calling the production validator or objective evaluator. The CPU fixture enumerates all 32 placements of five functions on two nodes and all 160 one-function anchor-to-candidate transitions, with heterogeneous costs and rounding. The route/constraint fixture enumerates all 27 index placements across three nodes times all 6 route indices: 144 endpoint-incompatible index tuples and 18 compatible tuples, including assignment to a disallowed transit node. It has two weighted scenarios, separation constraints and two alternative directed paths. Each fixture is evaluated under both objective modes.

For every tuple the driver compares its independent result with `mapping_from_solver_indices`, then compares candidate input reuse, model-phase reuse, incremental objective, dependency validation or fallback, and ordinary/combined cache hit results with the full candidate. Comparisons include status, mapping, complete ordered issues and objective fields; all complete assignment-and-route keys are checked. The cache calls exercise the internal cache seam directly, while 32 control combinations per fixture/mode also run the actual from-input CFGR search with deterministic nonbinding clocks and compare its final candidate, objective and logical work to the full-reference arm and independent finite optimum. A tight route-budget check verifies one logical evaluation and any returned incumbent's final full validation. These are small hand-constructed, bounded-arithmetic fixtures, not coverage of arbitrary models, multi-function partial dependencies or a global routing-space proof. Run with `ctest --test-dir BUILD_DIR --output-on-failure -R '^cfgr_finite_correctness$'`.

The driver reports candidate-level model-phase calls and uses an injected refresh failure followed by recovery as a candidate-level incremental-objective execution witness. Search-level counters separately verify input-validation reuse, cache hits, model-phase activation or estimator fallback, and dependency activation or route fallback. In each fixture/mode, all 16 cache-enabled search configurations have a hit; the CPU fixture's eight unshadowed model-phase configurations fall back, whereas the route fixture's eight activate. In both fixtures, the eight configurations enabling both partial switches shadow model-phase reuse in favor of the dependency path. CFGR multi-search does not expose an incremental-objective execution counter: search-level incremental activation is **unobservable**, and the candidate-level witness must not be presented as proof that every enabled search configuration executed it. These fixture-specific activation counts do not guarantee activation on other inputs or under binding budgets.

`cfgr_study_correctness` is a separate untimed gate for the 13 P12-planned input identities, with the candidate-selection policy recorded in `CFGR-STUDY-INPUT-CORRECTNESS-DESIGN.md` before candidate evaluation. It fully enumerates the fixed five-function CPU control's 32 placements and all 160 one-function transitions. For each of the twelve actual diversified train configurations it samples exactly 20 candidates at F=8 or 36 at F=16, including single-function moves and a deliberately incompatible route. Its independent, bounded integer oracle compares complete candidate results with the full evaluator and the seven P12 arm paths, plus the model-phase seam. Seven logical-cap-500 functional search results per input are independently recomputed and replayed; fake nonbinding clocks mean these are not historical P12 results or timed measurements. Each input has a fixed FNV-1a-64 semantic drift check, not a cryptographic provenance guarantee. The driver explicitly excludes overflow cases outside its checked bounded domain, does not enumerate the diversified space, and reports incremental search execution as unobservable. Run with `ctest --test-dir BUILD_DIR --output-on-failure -R '^cfgr_study_correctness$'`.

`candidate_cache_create_elapsed_ns` measures construction of the empty cache object, excluding the input snapshot. `candidate_cache_lookup_elapsed_ns` includes key construction and map lookup but not copying a hit result. The existing `candidate_cache_insert_elapsed_ns` remains inclusive of insertion and FIFO eviction; `candidate_cache_insert_only_elapsed_ns` and `candidate_cache_eviction_elapsed_ns` separately scope those operations. The inclusive timer contains both scopes and instrumentation, so do not add it to them. `candidate_cache_destroy_elapsed_ns` times explicit cache destruction, including stored results and container teardown but not input snapshots or any allocator-retained RSS. Cache destruction occurs after the search interval and before final verification, and is included in `total_elapsed_ns` and its availability classification. All timings are steady-clock instrumented scopes with observer overhead, not isolated native costs; cache-enabled execution is perturbed.

`candidate_mapping_validation_calls` increments immediately before the populated-mapping validator call, not on invalid indices or cache hits. `candidate_cache_peak_key_index_elements` is the maximum live sum of assignment and route index counts for one logical copy of the keys. `candidate_cache_peak_key_index_payload_bytes` is the source-defined logical payload for the two current key copies: twice that count times `sizeof(size_t)`, saturated at the maximum `uint64_t` if necessary. It is not a measurement of allocated memory or RSS and excludes vector capacity, map/deque nodes, results, input snapshots, allocator overhead and bookkeeping. No peak RSS or total-overhead measurement is reported.

In from-input search, final graph, adjacency and selected-group telemetry describe the last **attempted** pass. A pass that stops before constructing its graph can replace a prior completed graph with empty fields. The separately retained winning fields describe the winning pass when a winning function group exists; neither set should be interpreted as the last completed pass in all early-stop cases.

CFGR JSON emits `final_conflict_graph` and `final_structural_adjacency` for the last attempted pass, including typed endpoints, `kind`, nullable `issue_code` and `resource_id`. `winning_conflict_graph`, `winning_structural_adjacency` and `winning_selected_function_group` identify the pass that produced the retained non-seed improvement; they are `null` when the retained candidate is only the initial seed candidate or no improvement was retained. A later budget-limited or non-improving pass does not overwrite the winning telemetry.

```sh
/tmp/zonal-sdv-r01-build/mapping_path_compare --fixture all --middle-nodes 4 --seed 7 --order reference-first
```

Before invoking the recursive historical copy, a separate bounded visitor preflight must completely count the fixture's simple paths. A path or step guard result leaves the historical method `NotRun`, reports `routes_equivalent: null` and sets `search_truncated: true`; a partial reference result is never compared as complete. JSONL metadata identifies both current and historical source versions, graph configuration, seed, limits, order, raw guard/reference/BFS elapsed nanoseconds, route equivalence and truncation. The memory proxy `materialized_completed_path_count` is the number of completed `LinkPath` vectors retained by each selected-route method; it excludes vector capacity, allocator overhead, guard traversal and all other working storage, so it is not process RSS or allocated bytes. Raw one-shot fields are inputs for a later controlled paired experiment, not a performance-gain claim.

`mapping_greedy_compare` extends that guarded reference into the existing communication-aware greedy mapper without copying its placement algorithm. A private route-lookup callback is the only switched operation; function order, eligibility and relation checks, capacity calculations, incremental traffic score, node-index tie, final `validate_mapping`, `evaluate_mapping_cost`, and the fixed lexicographic objective remain shared code. The deterministic full fixture has four functions and five dependency edges over seeded sparse or dense topologies with 4-8 middle nodes:

```sh
/tmp/zonal-sdv-r01-build/mapping_greedy_compare --fixture all --middle-nodes 4 --seed 7 --order reference-first
```

Before any recursive historical call, a bounded preflight completely visits every ordered node pair. If its global path or link-inspection bound is reached, the historical full mapping is `NotRun`, all equivalence fields are `null`, `comparison_complete` is false and `search_truncated` is true. BFS truncation has the same no-proof interpretation. Each completed method reports one full mapping wall observation, accumulated route-lookup time, and combined final validator/evaluator time. Both methods use the same callback and evaluation timing boundaries; the guard is explicitly excluded from mapping wall time. Output also includes assignments, routes, candidate/validation status, the four objective components, detailed-metric availability and exact equivalence booleans. Historical path inspections are `null` because the immutable implementation has no such instrumentation. These are individual host observations for a downstream controlled experiment, not an AGX measurement or performance claim.

The finite-route solver bridge also exposes a deterministic `sized-v1` provider for 4/8/16/32/64 functions. Each invocation accepts only its selected partition and seed plus objective weights/scales; a training invocation therefore neither requires nor emits a future holdout seed. The four-node/12-link/ordered candidate topology remains fixed while scenario CPU/rate data changes with the supplied seed. The 64-function generation boundary has 63 edges and 252 route candidates; exhaustive oracle tests stop at 8 functions.

The same bridge exposes the deterministic scenario-aware constructive and best-improvement move/swap search over those finite endpoint-route candidates. The constructive pass scans functions and each function's allowed nodes in input order. For each node it scans suffix assignments in ordered Cartesian order until the first fully validated feasible rollout, allowing coordinated relation/route repair instead of pinning every suffix to its first node. It compares those rollouts with the exact configured solver objective, then exhaustively scans each enabled neighborhood before applying its strict best improvement. Every route combination considered is reconstructed through the C++ validator. Incremental objective evaluation and bounded exact-three and exact-four function reassignments are disabled by default and require `--incremental-objective`, `--max-three-function-move-combinations`, or `--max-four-function-move-combinations` explicitly. Exact reassignment scans choose distinct functions in index order and independently enumerate every non-current allowed node in input order; they are not limited to permutations of current placements. Each neighborhood cap is a separate invocation-global budget across every improvement iteration and every start, while candidate-evaluation, local-iteration and monotonic wall-time budgets remain common. Output and frozen candidates record both caps and exact consumed totals. Exhausting any bound retains the last fully applied validated improvement but cannot establish local optimality. Count truncation, timeout, validator infeasibility, and missing compatible route candidates remain distinct outcomes.

```sh
/tmp/zonal-sdv-r01-build/mapping_solver_bridge \
  --fixture sized --functions 8 --partition train --seed 101 \
  --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
  --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
  --objective robust --local-search \
  --max-candidate-evaluations 10000 --max-local-search-iterations 100 \
  --max-wall-time-ms 30000
```

The result is only a local optimum within the supplied finite route candidates, never a global routing or performance claim. Candidate-count, iteration and monotonic wall-time limits are separate outcomes. Wall time is checked between atomic full validator/objective evaluations, so one evaluation can cross the bound; the completed validated incumbent is retained and the result reports `wall_time_limit_reached`. The bridge rejects local-search optimization on the holdout partition, which remains evaluation-only.

`--deterministic-multi-start` is a disabled-by-default candidate policy. It runs the unchanged constructive policy first, then one alternate vector that selects each function's second allowed node when present (otherwise its first), in fixed function order. Both starts share one candidate-evaluation, local-iteration and monotonic wall-time budget; limits are not reset between starts. Only fully reconstructed and validator-accepted candidates can replace the global incumbent, and objective ties retain the earlier start. JSON adds the policy, attempted/completed-start counts and winning index only when this option is enabled. The option cannot be combined with an explicit `--search-start-node` vector and remains forbidden on holdout. This implementation has not been benchmarked and does not establish better quality or speed; a later controlled comparison must hold the total end-to-end budget constant.

`--balanced-deterministic-multi-start` selects a distinct opt-in allocation strategy while leaving `--deterministic-multi-start` as the greedy-share baseline. The public API selects the same behavior with `ScenarioAwareMultiStartAllocation::Balanced`. Candidate-evaluation and complete-iteration quotas are divided as evenly as possible across starts and sum to their global limits; remainder slots go to earlier starts. Every admitted start receives its initialization phase before any start enters neighborhood expansion, and a quota-truncated neighbor scan is never reported as locally optimal. All starts still observe one non-resetting monotonic deadline and invocation-global exact-three and exact-four combination budgets. JSON includes each attempted start's quotas, actual counts, exact-reassignment counts, termination, initialization state, local-optimum state and final feasible objective. Fatal status reduction covers every initialized start, so a later untouched state cannot hide an earlier invalid or unsupported improvement outcome. If a start's constructive feasibility search needs more candidates than its quota, initialization may remain incomplete even though slots were reserved; equal quotas do not guarantee equal wall time because candidate costs can differ.

`--adaptive-balanced-deterministic-multi-start` is a separate disabled-by-default strategy, also available as `ScenarioAwareMultiStartAllocation::AdaptiveBalanced`. It completes the same balanced initialization and first quota before reclaiming unused candidate and iteration capacity for the earliest start holding the best feasible objective. The local search has no resumable neighborhood cursor, so redistributed work is explicitly a restart from that start's retained assignment: initialization is evaluated again, `reinitializations` is incremented, and every repeated candidate evaluation and iteration is charged to the same invocation-global limits. JSON separates first-quota and redistributed quotas, actual work, termination, initial objective and final objective; it never labels the restart as a resumed scan. A partially scanned restart is not reported locally optimal, a later failure cannot erase the earlier validated incumbent, and hitting local optimality may leave redistributed capacity unused. The fixed balanced strategy and the default single-start path are unchanged. This policy has no quality or performance guarantee and has not been benchmarked or evaluated on holdout.

The bridge also provides opt-in local-search profiling with `--profile-local-search`. Profile output separates initialization and each enabled neighborhood's candidate evaluations and exact-reassignment combinations; examined and eligible neighbor counts; initial and final exact objective; termination; and `steady_clock` time around the top-level validator and indexed objective evaluation. An initial objective is reported only after initialization completes; a retained partial incumbent does not create a baseline. Each start reports `timing_attribution_known`; it is false when saturation of an earlier cumulative timing value makes subtraction-based per-start attribution ambiguous. Objective timing excludes the separately timed validator call. Clock reads and neighborhood timing are absent when profiling is off. Repeated `--search-start-node INDEX` selects an explicit complete start vector for train/validation sensitivity checks. Neither option permits holdout optimization. `tools/profile_mapping_local_search.sh PROVIDER NEW_OUTPUT_DIRECTORY` runs the fixed train-only 8/16/32/64, seed-101/202, nominal/robust matrix serially, refuses existing output and active solver processes, and writes KST/source hashes plus raw commands/stdout/stderr/exit records.

`mapping_local_search.py` adapts that result to the same frozen artifact used by SciPy. It revalidates the exact index vectors and objective through the provider before writing, retains a valid incumbent on search/time limits, and reports no artifact for a missing or rejected incumbent. Frozen publication uses the anonymous `O_TMPFILE` no-replace writer shared with the comparator; unavailable anonymous publication fails closed, and no temporary pathname is unlinked. An existing file or symlink is rejected without modifying its bytes. Schema-v4 artifacts require and self-hash the exact-four cap; schema-v1 through v3 artifacts remain readable and interpret the absent cap as zero without rewriting their older field set. The resulting artifact is evaluated only through the unchanged `mapping_holdout.py` path.

`mapping_comparator_outer_harness.py` is the public fixture-only observation entry point. It runs `mapping_comparator_supervisor.py` as a subprocess and measures until that process has published, flushed captured stdout and exited. The supervisor controls `mapping_comparator_launcher.py`, which controls the `mapping_comparator.py` worker. The worker covers provider model generation, the complete Greedy/SciPy/local method process, independent C++ validation, record construction, byte serialization, unique read-only staging and whole-file SHA-256. The controller validates staging without canonical publication. The supervisor rechecks provenance and staged bytes, samples only its approval interval, exclusively publishes and emits `eligibility: approval_within_budget`; this is deliberately not strict E2E eligibility.

Comparator method `four` is distinct from `cycle` and `incremental`: it uses the same full objective evaluation as `local`, keeps exact-three disabled, and enables only the fixed 10,000-combination exact-four cap with exact emitted-policy verification. The separate built-in `four_incremental` uses the identical budgets and exact-four cap but enables incremental objective evaluation, making evaluator attribution explicit. Overrides that change either evaluator mode or cap are rejected rather than relabelled. The direct bridge remains independently configurable for diagnostics.

The outer harness classifies the complete supervisor subprocess after exit. Over-target completion is `posthoc_ineligible`; the canonical artifact is preserved and labelled `posthoc_ineligible_preserved`, never silently removed. Within-target partial or unavailable provenance is `within_target_provenance_partial|unavailable`, not `eligible`. Even a future complete manifest would be only `within_target_posthoc_observed`. Every outer record has `trusted_production_claim: false`. The harness refuses pre-existing canonical or legacy `.late.raw` entries, including dangling symlinks, before spawning the supervisor.

The harness hashes the canonical path after supervisor exit and records whether it matches the supervisor digest, but explicitly reports `same_inode_guaranteed: false`: same-user path replacement between approval, hard-link publication and post-exit observation remains possible. Thus the harness provides complete supervisor-subprocess elapsed, including its publication/output/exit tail, but not a strict trusted-production artifact identity. Its own JSON serialization/stdout/exit is outside that interval. No layer claims a hard interrupt or deletes/overwrites pre-existing user artifacts.

Within-target comparator artifacts require a separate, no-replace `.receipt.json` containing the observed artifact digest and classification. Replay checks the receipt against the exact artifact bytes it consumes; missing, inconsistent or untrusted pairs are rejected. The receipt creation, post-exit hashing and outer output are outside the supervisor-subprocess timing interval, and neither receipt authenticity nor protection against replacement by the same user is claimed. Outer records omit private paths, but worker and supervisor records may still contain them and must be kept private. Files produced by earlier versions without receipts are not automatically promoted to current comparator observations.

Schema-v3 receipts expose a `comparison_sha256` commitment to the held-constant fixture, objective, private fixture arguments and target budget, independent of method, plus a separate `method_attribution_sha256` binding that comparison key to the selected method. Study admission must recompute and preregister the expected comparison digest from the planned inputs, then run `python3 tools/mapping_comparator_receipt.py --artifact ARTIFACT --expected-comparison-sha256 EXPECTED_DIGEST`; a mismatch exits nonzero. Verification without that option never reports `study_eligible: true`. A matching digest establishes input equality only: `authenticity_proven` and `same_uid_replacement_prevented` remain false. Schema-v1/v2 and earlier single-digest schema-v3 receipts remain readable but cannot pass this study-admission check.

On 2026-12-23 KST, a Release build with the optional SciPy tests enabled passed 72/72 CTest tests on the local, uncommitted worktree based on `1f04789`. After subsequent receipt and admission fixes, a further Release build passed 75/75 on 2026-12-25 KST. These are functional regression results, not a performance comparison or proof that a later committed source produces identical binaries.

The manifest hashes the resolved interpreter, provider, command file operands, loaded parent modules, explicit project modules and, for the current SciPy interpreter, discoverable NumPy/SciPy package trees including bundled native files. Distribution metadata gaps, an alternate interpreter, undisclosed dynamic imports and system dynamic-loader dependencies produce `dependency_proof_status: partial|unavailable`; they are never called complete. `--benchmark-mode` returns `benchmark_proof_unavailable` until complete dependency proof exists. Hash/recheck and read-only unique staging reduce but do not eliminate filesystem TOCTOU; immutable/content-addressed inputs or OS-level isolation remain necessary for a stronger claim.

```sh
python3 tools/mapping_comparator_outer_harness.py \
  --provider /tmp/zonal-sdv-r01-build/mapping_solver_bridge \
  --method greedy --budget-ms 30000 \
  --artifact /tmp/frozen-greedy.json \
  --fixture sized --objective nominal \
  --fixture-arguments-json '["--functions","4","--partition","train","--seed","101","--scenario-weight","1","--cpu-weight","10","--traffic-weight","1","--cpu-scale-ppm","1000000","--traffic-scale-bytes-per-second","1000000"]'
```

This harness is correctness infrastructure only. It has not run a performance matrix or holdout. Completion can exceed the target because there is intentionally no hard interruption; that case preserves the artifact with `posthoc_ineligible` classification rather than rewriting history or deleting evidence.

```sh
python3 tools/mapping_local_search.py \
  --provider /tmp/zonal-sdv-r01-build/mapping_solver_bridge \
  --fixture sized --functions 8 --partition train --seed 101 \
  --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
  --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
  --objective robust --max-candidate-evaluations 1000000 \
  --max-local-search-iterations 1000 --max-wall-time-ms 30000 \
  --freeze-candidate /tmp/frozen-local-search.json
```

Phase 1 solves train or validation, requires successful C++ source validation, and writes an explicit frozen artifact:

```sh
python3 tools/mapping_milp.py \
  --provider /tmp/zonal-sdv-r01-build/mapping_solver_bridge \
  --fixture sized --functions 4 --partition train --seed 101 \
  --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
  --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
  --objective nominal --compare-oracle \
  --freeze-candidate /tmp/frozen-mapping.json
```

The artifact contains the exact assignment-node and route-candidate vectors, source C++ validation record, and SHA-256 identities for the complete source model, topology projection, objective configuration, partition-invariant fixture configuration, source configuration, candidate vectors and source validation. Hash inputs use UTF-8-compatible ASCII JSON with sorted keys and compact separators. The topology projection omits only per-partition `cpu_execution_ns` and edge `rates`; the fixture identity omits only `partition` and `seed`. Additive build provenance fields are excluded from these semantic identities, so adding the revision does not invalidate the canonical model digest.

Every successful bridge result reports the build-time `source_revision`: the full Git `HEAD`, the same value with `-dirty`, or `unknown` when it cannot be established. Python adapters propagate that value and frozen artifacts retain it as additive metadata. These fields make generic development CLI output inspectable but do not make dirty or unknown binaries publishable. An external benchmark/publication runner must reject `unknown` and `*-dirty`, compute and record a SHA-256 digest of the exact executable bytes before execution, and bind that binary digest to the raw result. The in-process revision cannot substitute for the external binary digest or detect replacement after build.

Phase 2 is a separate evaluator. It requires the artifact and a holdout seed different from the frozen source seed, regenerates and hash-checks the source model, revalidates the frozen source candidate, verifies holdout topology/objective/fixture compatibility, and only then validates the same vectors on holdout:

```sh
python3 tools/mapping_holdout.py \
  --provider /tmp/zonal-sdv-r01-build/mapping_solver_bridge \
  --artifact /tmp/frozen-mapping.json --holdout-seed 303
```

Seed 303 is a published, previously used validation example and must not be described as a fresh or untouched holdout in a later study. A future holdout study requires a separately preregistered seed that has not already been exposed or used during development; no such new holdout is created here.

Duplicate singleton options, source/holdout seed reuse, direct holdout optimization in `mapping_milp.py`, and holdout oracle requests are rejected. A completed feasible or infeasible candidate validation is an evaluated holdout and exits zero; invalid/unsupported validation states and provider failures are operational errors and exit nonzero. Schema-v2 search-contract hashes establish only internal self-consistency and are reported as `self_consistent_unverified`; they are not signatures, external anchors, or proof of authenticity. Schema-v1 artifacts remain readable as `legacy_unverifiable` and are never promoted to a trusted integrity claim. Distinct seed values prevent identical replay through this generator, but do not establish statistical independence. This is an auditable workflow and experimental policy, not seed secrecy, cryptographic authentication, or prevention of a user invoking the local provider outside the workflow. All generated values are synthetic model inputs, not AGX calibration or performance evidence.

Holdout stdout is a public projection: candidate records expose only recognized status fields, numeric objective fractions, and the provider return code. Raw provider records, paths, revisions, diagnostics, and extension fields are private execution data and must not be published.

The read-only `clock_calibration` utility reports `CLOCK_MONOTONIC` resolution, back-to-back read intervals and local cross-process marker round-trip/midpoint discrepancy. The midpoint discrepancy includes IPC and scheduler asymmetry; it is an observed diagnostic, not a clock-error bound. It does not configure clocks or power modes. `realtime_baseline RUN_ID DURATION_MS WORK_ITERATIONS SEED` runs the six periodic task classes on one thread with an explicitly synthetic CPU loop and reports measured release lateness/response times; it is not a complete SDV runtime or calibrated task-cost baseline.

`workload_runner --run-id ID --scenario steady|perception-burst|logging-burst` emits deterministic CSV traces and applies synthetic control inputs to a bounded virtual plant. Its timestamps and fixed work-cost input are virtual/modelled values, not execution-time measurements.

## Measurement rules
On AGX-only stage, use CLOCK_MONOTONIC absolute release/event times in ns and record clock domain, resolution, observer overhead and measured uncertainty. Report p50/p95/p99; the unique-job deadline-miss count/rate (no valid result delivered by deadline) separately from exactly-once terminal counts; AI Goodput and result freshness; offered/achieved load; CPU/GPU throughput; power/thermal/clocks; and same-device baseline/proposed results. A job contributes at most once to the deadline-miss metric and once to exactly one terminal category; do not add these separate metrics together. Deadline, freshness and TTL are distinct dimensions. Modelled inter-node latency/traffic must be labelled modelled; emulated network behavior must be labelled emulated. One-way physical inter-node latency requires verified clock synchronization and uncertainty. HIL is not claimed for local virtual ECU testing.
