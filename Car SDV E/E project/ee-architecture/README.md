# P1 — Zonal E/E Architecture Design & Optimization

Status: PLANNED. Independent contribution: architecture/function allocation, not runtime scheduling.

## Problem
Compare Distributed (functional ECUs), Domain (functional consolidation), and Zonal (physical I/O grouping + central compute). Under a fixed synthetic vehicle workload, how can placement and topology reduce network cost/peak compute load while satisfying hardware affinity, capacity, deadlines and fault containment constraints?

## Design
- Model functions as a directed graph: compute estimate, RAM, period/deadline, payload/rate, dependencies, physical I/O location, allowed nodes, bench criticality.
- Model nodes/links: CPU/RAM capacities, supported interfaces, bandwidth, measured or estimated processing/transmission latency, failure domain, modeled cost.
- Distributed/domain/zonal topology definitions must expose equivalent functions and workload; disclose any unequal HW resources. Simulated 8/16/32/64 logical ECU cases do not imply physical ECU counts.
- Build signal/service mapping gateway on common platform: DBC decoding, validation, timestamp propagation, service abstraction. Keep driver/middleware reuse separate from own contribution.

## Optimizer formulation
Binary x[f,n] = function f mapped to node n; one mapping per function. Hard constraints: node capacity, required hardware affinity, modeled deadline bounds, link capacity, explicit separation/colocation rules. Handle infeasible inputs explicitly. Minimize weighted normalized end-to-end latency estimate + network bytes + peak CPU load + optional modeled resource cost. Do not mix quantities with incompatible units without normalization; publish weights and sensitivity.
Compare manual baseline, greedy (capacity + communication-aware), MILP/CP-SAT (solver version, time limit, bound/gap), then a proposed heuristic if evidence identifies a weakness. Separate model-predicted latency from measured latency; empirical maxima are not proven WCET.

## Experiments
1. Hold workload and resources comparable; vary architecture and logical ECU count.
2. Compare mapping algorithms on identical instances and constraints; report infeasible instances, solve time, objective and gap.
3. Validate predicted traffic/latency against bench traces, document mismatch.
4. On isolated bench, assess loss of central service/link and impacted functions; show local fallback for simulated plant only.
Metrics: link utilization, bytes/s, CPU/RAM utilization, P50/P95/P99 end-to-end latency where clock-valid, missed deadlines, mapping feasibility, solver runtime, fault impact. No real harness weight or cost savings without data.

## Deliverables
Topology diagrams, system/function allocation spec, machine-readable topology/function graph, optimizer code, constraint tests, model-vs-measurement report, safety/failure-domain analysis, demo and P1-specific portfolio.
Implementation directories to create when work begins: topology/, mapping/, gateway/, benchmarks/, tests/. Shared workload lives in common-platform.

## Performance-first target
Primary candidate: inter-node bytes/s reduction and feasible allocation versus communication-aware greedy on identical function graphs and hardware constraints; secondary: observed P99 latency, peak CPU utilization, solver time/gap and fault impact. Compare manual, greedy and solver baseline; do not claim optimality unless proven, or claim model-predicted gain as physical measurement. Select a specific measured bottleneck and proposed algorithm after profiling. Target ranges and evidence rules: [performance plan](../docs/performance-plan.md). Record actual issues and failed approaches in [troubleshooting](../troubleshooting/README.md).

## AGX-first execution scope (ADR-0002)
- Build Distributed/Domain/Zonal models, function graph, capacity/affinity validator and manual/greedy/MILP mapping **on AGX CPU**. Execute virtual ECUs/zones as separate AGX processes or namespaces while recognizing shared hardware fault domain.
- Baseline and proposed allocator on the same AGX instances under identical modeled resources. Inter-node bytes/s from the topology model is **model-predicted**; vcan/localhost throughput is **single-host emulation**. Neither is actual physical automotive network traffic.
- If topology costs/latency comparisons need independent physical nodes, propose Nano or MCU expansion after the AGX result is established. Physical experiments are optional, not a gate for P1 optimization claim if evidence level is stated.

## v0.2 research candidate
See [RESEARCH-DESIGN.md](RESEARCH-DESIGN.md): scenario-aware robust function placement under common resource/semantic constraints. Compare nominal optimizer vs robust optimizer to isolate objective choice; compare own heuristic to a solver with the same robust objective and time budget to isolate algorithm contribution. Report both average cost and worst-scenario headroom on unseen scenarios. No claim of a globally novel algorithm or physical multi-ECU traffic improvement from AGX-only evidence.
