# P1 — Zonal E/E Architecture Design & Optimization

Status: IN_PROGRESS. The EE-02 v0.1 independent mapping feasibility validator and an EE-03 host-only evaluator/manual/greedy/tiny-exhaustive baseline slice are implemented locally on `sdv/EE-02-mapping-validator`; solver work remains PLANNED. The C++ API, objective and synthetic values are AI-proposed and not an owner-frozen vehicle contract. Independent contribution: architecture/function allocation, not runtime scheduling.

## Problem
Compare Distributed (functional ECUs), Domain (functional consolidation), and Zonal (physical I/O grouping + central compute). Under a fixed synthetic vehicle workload, how can placement and topology reduce network cost/peak compute load while satisfying hardware affinity, capacity, deadlines and fault containment constraints?

## Design
- Model functions as a directed graph: compute estimate, RAM, period/deadline, payload/rate, dependencies, physical I/O location, allowed nodes, bench criticality.
- Model nodes/links: CPU/RAM capacities, supported interfaces, bandwidth, measured or estimated processing/transmission latency, failure domain, modeled cost.
- Distributed/domain/zonal topology definitions must expose equivalent functions and workload; disclose any unequal HW resources. Simulated 8/16/32/64 logical ECU cases do not imply physical ECU counts.
- Build signal/service mapping gateway on common platform: DBC decoding, validation, timestamp propagation, service abstraction. Keep driver/middleware reuse separate from own contribution.

## Current v0.1 feasibility validator (AI-proposed)
- Public types and entry point: `common-platform/include/ee/mapping.hpp`, `zonalsdv::ee::validate_mapping(problem, mapping)`. Code is kept under `common-platform/` per the current source-location decision. The caller supplies the candidate manual mapping; this slice contains no optimizer and does not prove the whole problem has no feasible solution.
- The validator separates `InvalidModel`, `InvalidMapping`, `InfeasibleMapping`, and `Feasible`. It checks exactly-one assignments, per-scenario periods and per-node execution costs, `0 < relative_deadline <= period`, allowed-node/interface/I/O-zone affinity, RAM and CPU capacity, colocation/separation/failure-domain relations, explicit directed paths for dependency edges, and per-scenario link bandwidth.
- CPU capacity uses microcores (`1,000,000` = one fully available core); each function demand is conservatively rounded up from `execution_ns_per_job / period_ns`. Payload-only link traffic uses exact rational message rates and is rounded up to bytes/s. The modeled CPU time input is bounded to one hour so fixed-point conversion remains overflow-safe. Protocol overhead, latency/schedulability, and physical fault-domain claims are not included.
- Numeric costs, capacities, rates, I/O-zone and failure-domain labels remain experiment inputs, not owner-approved vehicle values. A failure-domain label in this single-AGX model is purely logical.
- Reproduction from the project root: `cmake -S "common-platform" -B /tmp/ee-validator-build -G Ninja`, `cmake --build /tmp/ee-validator-build`, `ctest --test-dir /tmp/ee-validator-build --output-on-failure`. For the AGX workspace-local CMake toolchain, see [common-platform build notes](../common-platform/README.md).

## Optimizer formulation
Binary x[f,n] = function f mapped to node n; one mapping per function. Hard constraints: node capacity, required hardware affinity, modeled deadline bounds, link capacity, explicit separation/colocation rules. Handle infeasible inputs explicitly. Minimize weighted normalized end-to-end latency estimate + network bytes + peak CPU load + optional modeled resource cost. Do not mix quantities with incompatible units without normalization; publish weights and sensitivity.
Compare manual baseline, greedy (capacity + communication-aware), MILP/CP-SAT (solver version, time limit, bound/gap), then a proposed heuristic if evidence identifies a weakness. Separate model-predicted latency from measured latency; empirical maxima are not proven WCET.

The implemented baseline contract, exact ppm objective order, deterministic routing, exhaustive caps, status interpretation and synthetic fixtures are specified in [MAPPING-BASELINES.md](MAPPING-BASELINES.md). A greedy no-candidate result is not global infeasibility. Only the tiny oracle may report no feasible mapping, and only after its reported allowed-assignment and simple-route spaces are both complete.

## Experiments
1. Hold workload and resources comparable; vary architecture and logical ECU count.
2. Compare mapping algorithms on identical instances and constraints; report infeasible instances, solve time, objective and gap.
3. Validate predicted traffic/latency against bench traces, document mismatch.
4. On isolated bench, assess loss of central service/link and impacted functions; show local fallback for simulated plant only.
Metrics: link utilization, bytes/s, CPU/RAM utilization, P50/P95/P99 end-to-end latency where clock-valid, missed deadlines, mapping feasibility, solver runtime, fault impact. No real harness weight or cost savings without data.

## Deliverables
Topology diagrams, system/function allocation spec, machine-readable topology/function graph, optimizer code, constraint tests, model-vs-measurement report, safety/failure-domain analysis, demo and P1-specific portfolio.
Current validator/evaluator/baseline files are in `../common-platform/include/ee/`, `../common-platform/src/`, and `../common-platform/tests/`. A small in-memory multi-choice topology fixture and JSONL CLI now provide host-correctness comparison data; an external fixture loader, topology diagrams, gateway integration, controlled performance experiments and solver-backed optimizer modules remain unimplemented. Shared workload and the E/E host-correctness code live in common-platform.

## Performance-first target
Primary candidate: inter-node bytes/s reduction and feasible allocation versus communication-aware greedy on identical function graphs and hardware constraints; secondary: observed P99 latency, peak CPU utilization, solver time/gap and fault impact. Compare manual, greedy and solver baseline; do not claim optimality unless proven, or claim model-predicted gain as physical measurement. Select a specific measured bottleneck and proposed algorithm after profiling. Target ranges and evidence rules: [performance plan](../docs/performance-plan.md). Record actual issues and failed approaches in [troubleshooting](../troubleshooting/README.md).

## AGX-first execution scope (ADR-0002)
- Build Distributed/Domain/Zonal models, function graph, capacity/affinity validator and manual/greedy/MILP mapping **on AGX CPU**. Execute virtual ECUs/zones as separate AGX processes or namespaces while recognizing shared hardware fault domain.
- Baseline and proposed allocator on the same AGX instances under identical modeled resources. Inter-node bytes/s from the topology model is **model-predicted**; vcan/localhost throughput is **single-host emulation**. Neither is actual physical automotive network traffic.
- If topology costs/latency comparisons need independent physical nodes, propose Nano or MCU expansion after the AGX result is established. Physical experiments are optional, not a gate for P1 optimization claim if evidence level is stated.

## v0.2 research candidate
See [RESEARCH-DESIGN.md](RESEARCH-DESIGN.md): scenario-aware robust function placement under common resource/semantic constraints. Compare nominal optimizer vs robust optimizer to isolate objective choice; compare own heuristic to a solver with the same robust objective and time budget to isolate algorithm contribution. Report both average cost and worst-scenario headroom on unseen scenarios. No claim of a globally novel algorithm or physical multi-ECU traffic improvement from AGX-only evidence.
