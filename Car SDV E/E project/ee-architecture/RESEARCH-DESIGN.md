# P1 — Scenario-Aware Zonal E/E Architecture Optimization

Status PROPOSED. Independent contribution: placement and architecture trade-off, not runtime scheduling.

## Problem and hypothesis
A nominal allocation optimized using mean compute/traffic demand may concentrate correlated bursty functions and run out of headroom. Test whether one fixed placement optimized across multiple operating profiles improves held-out worst-scenario feasibility/headroom with bounded nominal cost. This is a candidate engineering contribution; robust allocation is not asserted new. No online relocation in core scope (state transfer, rollback and migration would be separate stretch work).

## Formal model
F functions; N logical ECUs; S training scenarios; E directed dependency edges. x[f,n] in {0,1}, sum_n x[f,n]=1. Allowed node and I/O affinity, memory and separation constraints. u[n,s] = sum_f x[f,n]*cpu_cost[f,n,s]/period[f,s]/capacity[n], normalized to node capacity. Use calibrated cost or explicitly synthetic parameters. Edge traffic w[e,s]=payload_bytes*message_rate; route over modeled links when endpoints differ. B[l,s] = sum of routed edge traffic + documented modeled protocol overhead. Normalize bandwidth by link capacity. Include routing consistency, CPU/memory/link limits per scenario and modeled latency-budget constraint if validated. Do not claim utilization alone guarantees schedulability. Infeasible or unknown solver results explicitly retained. Optional failure-domain separation only modeled; AGX processes do not create physical redundancy.

Nominal objective: mean normalized traffic plus mean peak utilization (predeclare weights). Robust objective: weighted mean traffic plus worst-scenario peak normalized utilization across nodes and scenario set, with optional worst-link utilization term. Use reference fixed scales independent of solution; publish weights and Pareto sensitivity. Hard capacity rules are identical in objective-isolation comparisons: train-scenario constraints for all robust-vs-nominal algorithms, plus separate comparison to nominal-only feasibility labelled separately. Candidate margin = 1 - max_{n,s} u[n,s]; report absolute/percentage-point changes. If no feasible mapping, report failure, not silently relax constraints. For holdout, evaluate same frozen maps, no refitting.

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
