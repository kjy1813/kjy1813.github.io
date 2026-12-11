# P2 — SDV Software Platform, Integration & Validation

Status: PLANNED. Independent contribution: runtime/service integration and automated verification, using P1 topology as a versioned input.

## Problem
When periodic control/health services and variable AI/telemetry workloads share a central Linux compute node, how can software preserve timing under contention without unnecessary AI throughput loss? How can integration and regression results be reproduced?

## Architecture
Vehicle applications → versioned service framework (registration, lifecycle, health, signal abstraction) → middleware (vSomeIP candidate) → runtime/queues/resource manager → Linux AP / RTOS MCU. Test orchestration spans all layers.
Use existing middleware implementation; own service logic, scheduler, monitoring, integration tests and evidence. MCU software may follow ASW/RTE-like/BSW-like layering, not a certified AUTOSAR implementation.

## Runtime research
Compare FIFO, static priority, EDF and proposed criticality-aware deadline policy + adaptive low-priority rate control. Laxity L = absolute deadline - current monotonic time - estimated remaining service time. Define tie-breaks, queue bounds, overload/drop policy, starvation limits and recovery hysteresis. Do not present user-space queue policy as OS scheduler or CAN arbitration.
Separate dispatch-time and completion-time metrics. Compare default Linux and tuned CPU affinity/priority/resource isolation with controlled config. AI TensorRT workload is optional until baseline works; record GPU/CPU synchronization and throughput. No hard-real-time guarantee from observed percentiles.
Ablate priority, deadline, affinity and adaptive rate separately. Preserve same offered workload and count discarded/expired tasks as not completed on time.

## Integration and validation
Contract/version checks, deterministic configuration, service startup/restart and health monitoring; test stale/missing data, bounded queues, local fallback, synthetic workload bursts. Automate host/SIL unit + integration tests with CMake/CTest or pytest; actual MCU bench tests separately labelled HIL only if physical hardware interfaces with simulated plant.
Stretch: sandbox OTA with version compatibility, atomic activation and rollback. No production vehicle update.

## Deliverables
Service API/interface doc, C++ framework/runtime code, deterministic test scripts, baseline/proposed measurements, ablation analysis, CI/CT result records, regression report, demo, P2-specific portfolio.
Implementation directories to create when work begins: services/, runtime/, resource-manager/, integration-tests/, benchmarks/.

## Performance-first target
Primary candidate: critical service P99 completion latency and deadline miss rate at fixed offered workload, with output equivalence and AI throughput guardrail. Strong comparisons include static priority and EDF, not just FIFO. Secondary: jitter, gateway processing delay, equivalent-coverage regression test duration and recovery time. Profile scheduling, queuing, execution and resource contention separately before choosing optimization. Target ranges and evidence rules: [performance plan](../docs/performance-plan.md). Record actual issues and failed approaches in [troubleshooting](../troubleshooting/README.md).

## AGX-first execution scope (ADR-0002)
- AGX Linux is the primary P2 performance device. First use local services, virtual ECUs, synthetic control, health and optional TensorRT AI load on the same machine to profile CPU/GPU contention, queueing, scheduling and timing.
- Baseline FIFO, priority and EDF vs proposed runtime on **the same AGX configuration**; record nvpmodel/power, clocks, thermal state, build and middleware versions, task losses and AI throughput guardrail.
- AGX-local service/process crashes can test lifecycle/recovery logic but cannot prove independent ECU failover during AGX power or kernel failure. Physical Nano+MCU is a later optional network/fallback study.

## v0.2 research candidate
See [RESEARCH-DESIGN.md](RESEARCH-DESIGN.md): measured interference and slack-aware admission control for AI jobs, with bounded in-flight inference and age-aware goodput. Compare tuned fixed AI rates and simple feedback, not just FIFO, at equal control requirements. No assumption of arbitrary CUDA kernel preemption or certified real-time behavior. Explicitly separate software queue policy from OS scheduling.
