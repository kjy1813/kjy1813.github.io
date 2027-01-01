# EE-03 mapping evaluator and baseline contract

Status: AI-proposed host-correctness baseline slice for review. This is not an owner-frozen objective, a solver result, a performance benchmark, or physical network evidence.

The separate fixed nominal/robust CPU objective fixture is specified in [OBJECTIVE-ISOLATION-FIXTURE.md](OBJECTIVE-ISOLATION-FIXTURE.md). The later [general finite-route MILP adapter](GENERAL-MAPPING-MILP.md) adds explicit weighted/scaled nominal and robust objectives without altering the APIs or lexicographic objective documented below.

## Public API and feasibility authority

`common-platform/include/ee/mapping.hpp` exposes:

- `evaluate_mapping_cost(problem, mapping)`
- `mapping_cost_less(left, right)`
- `manual_mapping_candidate(problem, mapping)`
- `capacity_aware_greedy_mapping(problem, limits)`
- `communication_aware_greedy_mapping(problem, limits)`
- `exhaustive_mapping_oracle(problem, limits)`

`evaluate_mapping_cost` returns the existing aggregate `MappingCost` plus a `MappingMetrics` detail set. Detail vectors preserve model order: node memory follows node order; CPU and link metrics use scenario order then node/link order; edge traffic uses scenario order then edge order; scenario headroom follows scenario order.

Every candidate accepted by a baseline is checked by `validate_mapping`. Invalid models are reported as `InvalidProblem`. Manual candidate shape or feasibility failure is `InvalidManualCandidate`. Greedy failure is `HeuristicNoCandidateFound`: it means that deterministic heuristic did not produce a feasible candidate, not that the instance has no solution.

The evaluator returns no cost for `InvalidModel` or `InvalidMapping`. It returns a diagnostic cost for a structurally valid `InfeasibleMapping`; candidate algorithms never treat that cost as a feasible incumbent.

## Objective, units and arithmetic

All four `MappingCost` components are unsigned integer parts per million (ppm), where `1,000,000` means 100% of the relevant modeled capacity. Ratios use conservative ceiling division and saturate at `uint64_t` maximum if the normalized value cannot be represented.

1. `worst_cpu_utilization_ppm`: maximum over every scenario/node pair. Per-function microcore demand first uses the validator formula `ceil(execution_ns_per_job * 1,000,000 / period_ns)`; demands are summed per node, then normalized by that node's microcore capacity.
2. `worst_memory_utilization_ppm`: maximum node memory sum divided by node memory capacity.
3. `worst_link_utilization_ppm`: maximum over every scenario/link pair. Payload bytes/s are rounded up exactly as in the validator and summed for every route that uses the link.
4. `aggregate_routed_traffic_utilization_ppm`: total payload link-byte volume across every route hop and scenario divided by total modeled link capacity across every link and scenario. A two-hop route counts the payload twice. Unused modeled links remain in the denominator. This component is comparable only when topology, scenarios and capacity budgets are frozen; it must not be used alone to rank unlike Distributed/Domain/Zonal link sets.

`mapping_cost_less` has one fixed lexicographic order with no hidden weights: worst CPU, worst memory, worst link, then aggregate routed traffic. A difference in an earlier component dominates every later component. This ordering is an AI proposal and requires owner review before use as an experiment conclusion.

## Detailed evaluator metrics

`common-platform/include/ee/mapping_metrics.hpp` defines the detailed result fields:

- `CapacityMetric`: `observed_value`, `capacity_value`, `utilization_ppm`, `observed_value_overflow`, `headroom_value`, and `headroom_ppm`.
- `NodeScenarioCpuMetric`: scenario ID, node ID and CPU `CapacityMetric`. Raw values are microcores.
- `NodeMemoryMetric`: node ID and memory `CapacityMetric`. Raw values are bytes and do not vary by scenario.
- `LinkScenarioTrafficMetric`: scenario ID, link ID and traffic `CapacityMetric`. Raw values are payload bytes/s.
- `EdgeScenarioTrafficMetric`: scenario/edge/source-node/destination-node IDs, logical `payload_demand_bytes_per_second`, actual `inter_node_bytes_per_second`, hop-counted `routed_link_bytes_per_second`, `route_hop_count`, and `routed_link_bytes_overflow`.
- `ScenarioHeadroomMetric`: minimum CPU, memory, link and combined resource headroom in ppm, plus total actual inter-node and routed link bytes/s and separate overflow flags.

Logical payload demand is computed for every edge, including colocated endpoints. Actual inter-node traffic is zero for a colocated edge and equals payload demand otherwise. Routed link traffic is actual inter-node traffic multiplied by route hops, so a 100 bytes/s edge over two links reports 100 bytes/s inter-node traffic and 200 link-bytes/s routed traffic. Per-link metrics still report 100 bytes/s on each link.

Raw headroom is `capacity - observed` in the enclosing unit. Normalized headroom is `1,000,000 - utilization_ppm`; negative values represent overload. Both use signed 64-bit optionals. A headroom is `UNKNOWN` (`std::nullopt`) when the observed sum overflowed, the signed difference is not representable, or normalized headroom has a zero capacity denominator. For zero capacity and zero load, the preserved aggregate convention reports zero utilization and raw zero headroom, but normalized headroom is `UNKNOWN`. Saturated observed values remain visible with `observed_value_overflow=true`; their utilization is the existing saturated-value ratio and is not presented as an exact load.

Scenario minimum CPU/memory/link headroom is `UNKNOWN` if any member of that resource class has unknown normalized headroom. Combined resource headroom is `UNKNOWN` when any included class is unknown. A model with no links has `minimum_link_headroom_ppm=UNKNOWN`, and combined headroom excludes the absent link class. Invalid models or structurally invalid mappings return neither aggregate cost nor detailed metrics. Structurally valid infeasible mappings retain both as diagnostics, while candidate acceptance still requires `validate_mapping(...).feasible()`.

## Deterministic candidates and routing

- Manual: preserves the supplied mapping and reports the validator result.
- Capacity-aware greedy: visits functions in `problem.functions` order. Eligible nodes are scored by resulting worst CPU ppm, resulting worst memory ppm and node-vector index.
- Communication-aware greedy: uses incremental routed link-byte volume to already placed neighbors first, followed by resulting worst CPU ppm, memory ppm and node-vector index. It does not account for edges whose other endpoint is not yet placed.
- Greedy routing: after placement, each inter-node edge uses a bounded breadth-first search for the first canonical simple directed path: fewest hops, then stable link-vector order. This is the same selected path and tie order as the depth-ordered reference visitor. It does not try a longer route when that first route violates bandwidth. Such a completed heuristic failure remains `HeuristicNoCandidateFound`; path-budget truncation is instead `SearchLimitReached`.
- Exhaustive oracle: enumerates the Cartesian product of each function's `allowed_nodes` in function-vector and allowed-node-vector order. For each assignment it enumerates every combination of simple directed edge paths in edge-vector order. Paths are ordered by hop count, then stable depth-first/link-vector order. Every complete candidate is passed to `validate_mapping`; equal objective vectors retain the first enumerated feasible candidate.

The exhaustive/reference path visitor remains an iterative depth-limited traversal. This preserves its documented order without a graph-depth call stack. Greedy does not invoke that all-path visitor: its dedicated BFS records one predecessor per discovered node and stops when it first discovers the destination. Both mechanisms omit cycles, and the v0.1 validator accepts only simple directed paths. The exhaustive oracle is therefore exhaustive only over allowed-node assignments and simple directed routes represented by the supplied model.

## Search bounds and result interpretation

Both greedy entry points now require `GreedySearchLimits`; this is an intentional source-incompatible API change so callers cannot omit the work bound. `ExhaustiveSearchLimits` adds the same path field to its existing two caps. There are no hidden defaults:

- `maximum_assignment_combinations`: maximum complete assignment vectors entered.
- `maximum_route_combinations`: maximum complete route combinations passed to evaluation across all assignments.
- `maximum_path_exploration_steps`: maximum directed-link inspections across the entire API call. Greedy charges one step for each link-vector entry inspected while expanding a BFS-discovered node. Exhaustive charges one step for each entry inspected from a reachable depth-limited simple-path prefix. Both count source mismatches, already discovered/visited destinations and dead-end work. Colocated routes inspect no link and cost zero steps.

The result reports assignment, route and `path_exploration_steps` counts. `path_exploration_limit_reached` identifies path-work truncation instead of conflating it with assignment or complete-route caps. For communication-aware greedy, scoring queries and final route construction share one call-wide path budget; capacity-aware greedy spends that budget during final route construction. A greedy path-limit result is `SearchLimitReached`, not `HeuristicNoCandidateFound`.

Because greedy BFS expands each discovered node at most once while the exhaustive/reference visitor restarts traversal for each target hop count and may revisit a node through multiple simple prefixes, the same numeric cap can stop them at different points. Reaching the cap is not itself truncation: a result is complete when the destination is found on the final permitted inspection or an unreachable BFS frontier is exhausted exactly at the cap. A subsequent required inspection with no budget remaining sets `path_exploration_limit_reached=true`.

For exhaustive search, `assignment_space_complete` states whether all allowed-node assignment vectors were reached; `routing_space_complete` states whether all simple-route combinations for that assignment space were reached. Any of the three limits returns `SearchLimitReached`, although the result may retain the best feasible incumbent seen before the cap. A path-limit result sets `path_exploration_limit_reached=true` and `routing_space_complete=false`; assignment completeness remains independent and can be true when truncation occurs inside the final assignment.

`ExhaustiveNoFeasibleMapping` is returned only when both spaces completed, the path limit was not reached and every enumerated candidate failed validation. It is not a statement about omitted routing models, non-simple paths, nodes excluded by `allowed_nodes`, or a different model. Exhaustive search retains only paths discovered for the current assignment, and their generation is bounded by the global exploration-step limit. The number of simple paths can still be exponential, so a caller must choose a deliberately finite bound and treat truncation as incomplete search, not proof.

## Synthetic test fixtures

`common-platform/tests/mapping_baseline_fixtures.hpp` contains test-only, configurable synthetic fixtures:

- A two-function/two-node fixture distinguishes capacity-aware balancing from communication-aware colocation.
- A one-assignment topology has an infeasible direct link and a feasible two-hop path. It proves that greedy may fail while exhaustive routing finds a candidate and verifies route-cap completeness accounting.
- A layered high-branching topology has four reachable dead ends and 64 simple source-to-sink routes. A 60-step bound is observed exactly by exhaustive, capacity-aware and communication-aware calls before any exhaustive route combination is evaluated; each reports `SearchLimitReached` without an infeasibility claim.
- Sparse and dense internal routing fixtures compare greedy BFS directly with the retained depth-ordered reference visitor. They cover stable equal-hop link-vector ties, success on the final permitted inspection, one-step-short truncation, complete unreachable-frontier exhaustion and zero-cost colocated routing.
- A two-scenario/three-node fixture includes a colocated edge and a two-hop inter-node edge. Expected nominal values include node-A CPU 150,000 microcores (150,000 ppm), node-A RAM 20/100 bytes (200,000 ppm), 100 bytes/s on each routed link (100,000 ppm), 100 bytes/s actual inter-node traffic, 200 link-bytes/s routed traffic and 800,000 ppm combined headroom. Burst expectations are 500,000 ppm worst CPU, 200 bytes/s per routed link, 200 bytes/s inter-node traffic, 400 link-bytes/s routed traffic and 500,000 ppm combined headroom.
- Shared eight-function logical chains use the same function and seven edge IDs for three variants: Distributed has eight nodes, Domain has four contiguous-pair nodes, and Zonal has four interleaved-pair nodes. Each has two scenarios, total modeled CPU capacity of 4,000,000 microcores, total RAM of 512 bytes and complete directed synthetic links of 100,000 bytes/s.
- The runnable `ee03-small-placement-v1` fixture replaces forced placement with four shared functions, three shared scenarios (`steady`, `perception-burst`, `logging-burst`) and two allowed nodes per function. Each topology has five nodes, 4,000,000 total microcores, 1,000 total modeled RAM bytes, eight directed links and 1,600,000 total modeled link bytes/s. Distributed is a five-peer bidirectional chain, Domain is four leaves around one hub, and Zonal is a dual-central tree with three leaves. These structures are intentionally different while aggregate modeled resources remain matched.

The eight-function fixture forces each function to one allowed node. It checks equivalent logical identities, model validity, deterministic routing and baseline feasibility; it does not compare placement quality or prove that any architecture is better. Values are synthetic, unusually small RAM units are test conveniences, and no JSON fixture loader or calibrated AGX cost is included.

`mapping_benchmark` runs manual, capacity-aware, communication-aware and exhaustive-oracle candidates for all three small topologies and writes newline-delimited JSON. Output includes actual assignments and routes, validation/candidate statuses, all aggregate and raw detailed metrics, observed single-call elapsed nanoseconds, configured search limits, source revision/dirty marker, compiler/C++/build information, runtime system/kernel/machine fields and explicit caveats. Source revision is regenerated before each benchmark target build: it is the current Git `HEAD`, suffixed with `-dirty` for tracked, staged or untracked changes under `common-platform`, or `unknown` when Git or either query is unavailable. The output labels this as `build-time` and identifies the scope as the `common-platform` source tree; files elsewhere in the repository are intentionally outside that dirty-state claim. It deliberately omits the host name. There is no RNG, so `seed` and `rng` are `null`. Timing is raw `std::chrono::steady_clock` host observation for run metadata only; it is not a controlled timing comparison or performance claim.

`mapping_path_compare` is a separate, tool-local route-selection harness and does not change the optimizer API or either routing implementation. Its historical method is a verbatim, explicitly namespaced copy of the `canonical_paths` implementation in immutable commit `0d66168d8acc9e0388e8987b454da70905ad1b87`: recursive simple-path enumeration, eager completed-path storage, stable sort by hop count and selection of the first path. A bounded preflight using the retained visitor runs before that unmodified copy. Only a complete preflight permits the historical call; path-count or inspected-link-step exhaustion skips it and makes equivalence unknown. Current BFS and reference calls each report raw single-call elapsed time. The allocated-path-count proxy reports completed path vectors retained as method output: every simple path for the historical method, one selected path for successful BFS and zero for no path. It deliberately excludes bytes, allocator overhead, vector capacity and other working storage. Seed controls deterministic fixture link order; equal-hop ties remain link-vector-order tests. Timing/order controls exist for later paired execution, but no result from this harness alone supports a performance gain.

`mapping_greedy_compare` uses one private callback seam in the existing communication-aware greedy implementation to run that guarded historical lookup and current BFS through otherwise identical code. It does not duplicate placement, scoring, ties, constraints, validation, evaluation or objective logic. The reference preflight covers every ordered node pair before any unbounded generation; a path/step guard or BFS limit makes all equivalence fields unknown and cannot prove equality or inequality. Complete sparse/dense comparisons check candidate status, exact assignment and route vectors, validation reports, the existing four-component lexicographic cost and every detailed evaluator metric. Shared instrumentation reports individual full-mapping wall time, accumulated routing callback time and combined final validator/evaluator time; preflight is outside mapping wall time. The historical implementation has no inspected-link counter, and materialized path count is not a byte/RSS measurement. Inputs, seed, method order, hard limits, graph scale and both source revisions are emitted for a downstream controlled AGX experiment; no host smoke value is a performance conclusion.

The small fixture uses `100,000` greedy path inspections and exhaustive limits of 16 assignments, 16 route combinations and 1,000,000 path inspections. Its tree topologies have one simple route for each endpoint pair, so a complete oracle visits exactly 16 assignment and route combinations. The Domain all-hub assignment is intentionally infeasible under the matched node capacity, leaving 15 feasible placements; incompleteness is not inferred from that rejection. `mapping_benchmark_tests` independently constructs and evaluates all 16 assignment vectors with a separate tree-route builder, checks the same selected mapping/cost, validates every reported candidate, verifies real alternate communication-aware choices, checks deterministic raw metrics and confirms the three topology degree structures and matched resources.

## Verification and remaining limits

On 2026-12-17 KST, the bounded-search TDD regression first failed to compile because the public limits, counters and greedy signatures did not exist. The later greedy-BFS regression then failed on the intended exact-cap and complete-unreachable cases while `first_canonical_path` still used iterative hop-depth. After implementation, the strict-warning focused drivers observed path/tie parity with the retained reference, the exact 60-step cap for exhaustive and both greedy paths, and complete tiny instances matching independently enumerated candidate sets. The small benchmark regression additionally checks all 16 assignment vectors in each topology. On 2026-12-18 KST, the standalone historical-copy comparison regression failed first at link time, then passed sparse/dense route equality, seeded stable tie, complete no-path and reference-guard cases. Full CTest evidence is recorded in the session log. This was host correctness only. The directed-link counters and CLI elapsed fields are raw observations, not a performance benchmark or improvement claim. No AGX performance comparison, solver gap, MILP/CP-SAT dependency, protocol overhead, latency/schedulability proof, physical fault-domain validation or global architecture conclusion was produced.
