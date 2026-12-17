# EE-03 mapping evaluator and baseline contract

Status: AI-proposed host-correctness baseline slice for review. This is not an owner-frozen objective, a solver result, a performance benchmark, or physical network evidence.

## Public API and feasibility authority

`common-platform/include/ee/mapping.hpp` exposes:

- `evaluate_mapping_cost(problem, mapping)`
- `mapping_cost_less(left, right)`
- `manual_mapping_candidate(problem, mapping)`
- `capacity_aware_greedy_mapping(problem)`
- `communication_aware_greedy_mapping(problem)`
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
- Greedy routing: after placement, each inter-node edge uses the first canonical simple directed path: fewest hops, then stable depth-first/link-vector order. It does not try a longer route when that first route violates bandwidth. Such a failure remains `HeuristicNoCandidateFound`.
- Exhaustive oracle: enumerates the Cartesian product of each function's `allowed_nodes` in function-vector and allowed-node-vector order. For each assignment it enumerates every combination of simple directed edge paths in edge-vector order. Paths are ordered by hop count, then stable depth-first/link-vector order. Every complete candidate is passed to `validate_mapping`; equal objective vectors retain the first enumerated feasible candidate.

Cycles are omitted because the v0.1 validator accepts only simple directed paths. The exhaustive oracle is therefore exhaustive only over allowed-node assignments and simple directed routes represented by the supplied model.

## Search bounds and result interpretation

`ExhaustiveSearchLimits` has two caller-required global caps and no hidden defaults:

- `maximum_assignment_combinations`: maximum complete assignment vectors entered.
- `maximum_route_combinations`: maximum complete route combinations passed to evaluation across all assignments.

The result reports both evaluated counts. `assignment_space_complete` states whether all allowed-node assignment vectors were reached; `routing_space_complete` states whether all route combinations for that assignment space were reached. `SearchLimitReached` overrides candidate/no-candidate interpretation when either cap truncates the search, although the result may retain the best feasible incumbent seen before the cap.

`ExhaustiveNoFeasibleMapping` is returned only when both spaces completed and every enumerated candidate failed validation. It is not a statement about omitted routing models, non-simple paths, nodes excluded by `allowed_nodes`, or a different model. The oracle eagerly materializes simple paths per edge, so path generation can be exponential before the route-combination cap is reached; use it only for deliberately tiny instances.

## Synthetic test fixtures

`common-platform/tests/mapping_baseline_fixtures.hpp` contains test-only, configurable synthetic fixtures:

- A two-function/two-node fixture distinguishes capacity-aware balancing from communication-aware colocation.
- A one-assignment topology has an infeasible direct link and a feasible two-hop path. It proves that greedy may fail while exhaustive routing finds a candidate and verifies route-cap completeness accounting.
- A two-scenario/three-node fixture includes a colocated edge and a two-hop inter-node edge. Expected nominal values include node-A CPU 150,000 microcores (150,000 ppm), node-A RAM 20/100 bytes (200,000 ppm), 100 bytes/s on each routed link (100,000 ppm), 100 bytes/s actual inter-node traffic, 200 link-bytes/s routed traffic and 800,000 ppm combined headroom. Burst expectations are 500,000 ppm worst CPU, 200 bytes/s per routed link, 200 bytes/s inter-node traffic, 400 link-bytes/s routed traffic and 500,000 ppm combined headroom.
- Shared eight-function logical chains use the same function and seven edge IDs for three variants: Distributed has eight nodes, Domain has four contiguous-pair nodes, and Zonal has four interleaved-pair nodes. Each has two scenarios, total modeled CPU capacity of 4,000,000 microcores, total RAM of 512 bytes and complete directed synthetic links of 100,000 bytes/s.

The eight-function fixture forces each function to one allowed node. It checks equivalent logical identities, model validity, deterministic routing and baseline feasibility; it does not compare placement quality or prove that any architecture is better. Values are synthetic, unusually small RAM units are test conveniences, and no JSON fixture loader or calibrated AGX cost is included.

## Verification and remaining limits

On 2026-12-17 KST, a clean GNU 13.3.0/Ninja build under `/tmp/opencode/ee03-metrics-build` passed all five CTest targets in 0.33 s: workload, workload contract, mapping validator, mapping evaluator and mapping baseline tests. Direct drivers reported 17 validator, 17 evaluator and 17 baseline checks. This was host correctness only. No AGX performance benchmark, solve-time measurement, MILP/CP-SAT dependency, protocol overhead, latency/schedulability proof, physical fault-domain validation or global architecture comparison was performed.
