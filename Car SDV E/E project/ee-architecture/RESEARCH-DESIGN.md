# P1 — Scenario-Aware Zonal E/E Architecture Optimization

Status PROPOSED. Independent contribution: placement and architecture trade-off, not runtime scheduling.

## Problem and hypothesis
A nominal allocation optimized using mean compute/traffic demand may concentrate correlated bursty functions and run out of headroom. Test whether one fixed placement optimized across multiple operating profiles improves held-out worst-scenario feasibility/headroom with bounded nominal cost. This is a candidate engineering contribution; robust allocation is not asserted new. No online relocation in core scope (state transfer, rollback and migration would be separate stretch work).

## Formal model
F functions; N logical ECUs; S training scenarios; E directed dependency edges. x[f,n] in {0,1}, sum_n x[f,n]=1. Allowed node and I/O affinity, memory and separation constraints. u[n,s] = sum_f x[f,n]*cpu_cost[f,n,s]/period[f,s]/capacity[n], normalized to node capacity. Use calibrated cost or explicitly synthetic parameters. Edge traffic w[e,s]=payload_bytes*message_rate; route over modeled links when endpoints differ. B[l,s] = sum of routed edge traffic + documented modeled protocol overhead. Normalize bandwidth by link capacity. Include routing consistency, CPU/memory/link limits per scenario and modeled latency-budget constraint if validated. Do not claim utilization alone guarantees schedulability. Infeasible or unknown solver results explicitly retained. Optional failure-domain separation only modeled; AGX processes do not create physical redundancy.

### Implemented validator slice v0.1 (AI-proposed, not owner-frozen)

The first EE-02 implementation under `common-platform/include/ee/` and `common-platform/src/` validates a caller-supplied manual mapping only; it does not optimize or prove that no feasible mapping exists. Its typed C++ input uses scenario-specific periods, per-node/per-scenario execution cost in ns/job, a scalar relative deadline constrained to `0 < D <= T[s]`, node memory and CPU capacity, required interfaces/I/O zones, grouped colocation/separation/failure-domain relations, directed dependency edges, explicit link-ID paths and per-scenario rational message rates. Model values remain configurable and synthetic until calibrated/reviewed.

The v0.1 CPU capacity unit is microcores (`1,000,000` = one fully available core). Function utilization is conservatively rounded up as `ceil(execution_ns_per_job * 1,000,000 / period_ns)` before summing. Execution-cost inputs and periods are bounded to one hour so this fixed-point conversion is checked without floating-point comparison. The cost-vs-deadline check is necessary but not sufficient for schedulability. Edge traffic is payload-only bytes/s from an exact numerator/denominator rate, rounded up; protocol overhead and modeled latency are not enforced in this slice. A route is an explicit simple directed path per edge; a colocated edge has an empty path. Capacity, rate and failure-domain inputs are model values, not AGX measurements or physical fault domains.

Validation results distinguish `InvalidModel`, `InvalidMapping`, `InfeasibleMapping`, and `Feasible`. An infeasible result applies only to the supplied candidate mapping; without an optimizer/exhaustive oracle it is not a proof that the whole instance is infeasible.

### Implemented EE-03 baseline slice (AI-proposed, not owner-frozen)

The public evaluator and deterministic manual, capacity-aware greedy, communication-aware greedy and tiny exhaustive APIs are implemented under `common-platform/`. The fixed comparison vector uses integer ppm in lexicographic order: worst scenario/node CPU, worst node RAM, worst scenario/link traffic, then aggregate routed link-byte volume divided by all scenario-link capacity. There are no hidden weights. The evaluator also exposes raw and normalized per-node CPU/RAM, per-link traffic, logical-vs-inter-node-vs-hop-counted edge traffic and per-scenario headroom, with explicit saturation flags and `UNKNOWN` optional headroom. Exact arithmetic, units, routing order, search counts/statuses, synthetic test fixtures and limitations are frozen for this slice in [MAPPING-BASELINES.md](MAPPING-BASELINES.md).

This slice is B0/B1/B2 plus a small correctness oracle, not B3/B4. Greedy uses one deterministic shortest simple directed path and may miss a feasible alternate route; its failure status never claims global infeasibility. Greedy scoring/routing and the oracle use an explicit call-wide directed-link-inspection budget that includes unusable links and dead-end exploration. The oracle also caps allowed-node assignments and complete simple-route combinations. Any cap returns `SearchLimitReached`; `ExhaustiveNoFeasibleMapping` requires both reported spaces complete and no path-budget truncation. Iterative path generation removes graph-depth recursion and bounds generated-path storage by explored work, but the simple-path space remains exponential and this is not a scalable solver.

Nominal objective: mean normalized traffic plus mean peak utilization (predeclare weights). Robust objective: weighted mean traffic plus worst-scenario peak normalized utilization across nodes and scenario set, with optional worst-link utilization term. Use reference fixed scales independent of solution; publish weights and Pareto sensitivity. Hard capacity rules are identical in objective-isolation comparisons: train-scenario constraints for all robust-vs-nominal algorithms, plus separate comparison to nominal-only feasibility labelled separately. Candidate margin = 1 - max_{n,s} u[n,s]; report absolute/percentage-point changes. If no feasible mapping, report failure, not silently relax constraints. For holdout, evaluate same frozen maps, no refitting.

The runnable [R-03 objective-isolation fixture](OBJECTIVE-ISOLATION-FIXTURE.md) deliberately narrows this proposal to an equal-weight CPU-only counterexample: complete C++ enumeration and an optional SciPy MILP choose opposite fixed mappings under mean peak versus worst peak. It is correctness evidence for separating objectives, not implementation of the full traffic/topology formulation above.

The later [R-04 finite-route MILP adapter](GENERAL-MAPPING-MILP.md) supports arbitrary small typed `MappingProblem` inputs, all currently implemented validator hard constraints, directed endpoint-specific route candidates, weighted mean routed traffic and either weighted mean or worst-scenario CPU peak. It reports status/bound/gap/incumbent separately and revalidates every incumbent in C++. Its proof scope is deliberately restricted to caller-supplied finite route candidates; it does not establish infeasibility or optimality over omitted paths and remains host-correctness baseline work rather than a scalable or measured optimizer result.

## Baseline and contribution separation
- B0 reproducible manual/static allocation, defined by rules before seeing holdout.
- B1 capacity-aware greedy with stable tie-breaks.
- B2 communication-aware greedy (incremental traffic and headroom).
- B3 nominal objective MILP/CP-SAT, and B4 robust objective same solver. Same constraints, scenario set, time budgets; isolate objective effects.
- P1 candidate: scenario-aware constructive placement + best-improving feasible move/swap local search; optimize same robust objective as B4. Compare time-to-feasible, objective/bound/gap, tail scenario headroom. Seeded restarts only within equal time budget. If simple solver dominates, use solver and emphasize validated architecture decision rather than claiming heuristic improvement.
CP-SAT integer scaling and rounding checked by independent validator; solver UNKNOWN != infeasible. Tiny brute-force oracle for 4–8 functions if tractable. Record solver availability/threads; ARM64 install may require alternative solver or model-only oracle for small instances.

## Algorithm outline (candidate)
1. Order by constraint tightness, worst demand and high communication degree.
2. For each function enumerate eligible nodes; reject hard-constraint violations; score incremental scenario objective with deterministic ties.
3. If no feasible node, bounded backtracking or repair; if unresolved label no solution found.
4. Improve by feasible single moves and pair swaps. Stop at time/iteration budget. Check full objective against independently computed value. Best feasible incumbent retained; compare under equal seeds/budgets.
5. Freeze placement; replay independent scenario set and verify output semantics, traffic accounting and model vs AGX emulation.
Complexity and objective-delta caching measured; no arbitrary optimization guarantee.

## Experiments
- Same topology/capacity and input for algorithm comparison; separately compare Distributed/Domain/Zonal at explicitly fixed modeled resource budget, or disclose budget variation. No topology wins guaranteed.
- Training profiles steady + bursts + logging; holdout correlated demand with unseen seeds/intensities, low-load and concentrated I/O. Sweep workload scale; count feasible solutions, overloads, headroom, bytes/s, latency estimate and optimizer time.
- Sensitivity on scenario weights, resource budgets and communication penalty; remove worst-scenario term (ablation), compare local search on/off. If robust design sacrifices traffic, quantify trade-off; if held-out failure, diagnose calibration/constraints.
- Execute representative vECU graphs on AGX and compare trace-accounted logical traffic and actual single-host processing latency against modeled costs. Physical wire performance requires optional multi-node extension.
Primary candidate KPI: held-out worst peak utilization/headroom with bound on nominal traffic and exact function/constraint coverage; traffic reduction remains secondary candidate. Freeze metric and minimum meaningful change after baseline, before proposed tests. See experiment-matrix.md.

## Expected artifacts and interview questions
Function graph and topology spec, independent validator, strong baselines and optimizer, raw traces, model-vs-measurement residuals, Pareto/heatmap/feasibility curves, failed-attempt TS cases, ADR on local-vs-central decisions. Answer: why not just centralize; what constraint forced local placement; when nominal solution is good enough; does solver quality justify time cost? Conclusion conditional on observed evidence.
