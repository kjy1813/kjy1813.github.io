# P2 — SDV Software Platform, Integration & Validation

Status: IN_PROGRESS. Independent contribution: runtime/service integration and automated verification, using P1 topology as a versioned input. A minimal single-host worker/service prototype is implemented and CMake/CTest-tested on `sdv/SW-03-runtime`, stacked on the C++ CI branch; it is not yet merged or a production runtime. Versioned service-contract negotiation and forced cancellation remain outside this prototype.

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

## Current local prototype
- `VehicleServiceFramework` provides one in-process virtual ECU with a bounded pending queue, service registration, owner-thread start/stop/restart, duplicate run/task/sequence rejection, and a terminal-outcome ledger capped at the CP-02 one-million-release limit per framework instance. The ledger persists across stop/restart; construct a new framework for a new accounting epoch. A synchronous handler return is the local result-delivery event in this prototype; it is not a transport measurement. Handler exceptions map to the AI-proposed `DROPPED/HANDLER_FAILED` extension documented in CP-02; owner review is pending. `CapacityReached` is a pre-admission rejection, not a terminal outcome. The runtime does not model separate process failure domains or a Linux scheduler policy.
- `validate_signal` checks run/source identity, schema version, typed value/unit/range, expected source, coordinate frame, source validity, distinct duplicate/regressing sequence outcomes, clock-domain comparability, future timestamps and freshness. Freshness age equal to the limit is accepted; a different clock domain is explicitly classified incomparable. These are in-memory API errors; event-file serialization and cross-clock conversion are not implemented.
- `runtime_baseline` drives periodic CPU-only synthetic work through the real worker/service path, emitting per-job release/response/terminal CSV rows and summary metrics. The `on|off` trace-mode argument toggles bounded trace collection; lost trace rows are counted. The CLI labels these runs `MEASURED_SYNTHETIC_CPU_WORKLOAD`; a run can only be called multi-worker when its recorded worker count confirms that configuration. The command is:

```sh
runtime_baseline RUN_ID REPEATS JOBS WORK_ITERATIONS WORKERS QUEUE_CAPACITY \
  fifo|static-priority|edf on|off PERIOD_NS RELATIVE_DEADLINE_NS \
  [--csv-output PATH] [--bundle-output PATH] [--seed N] \
  [--trace-capacity N] \
  [--task ID,JOBS,PERIOD_NS,DEADLINE_NS,PHASE_NS,PRIORITY,BURST_SIZE,WORK_ITERATIONS]...
```

- `sdv-integration` builds with CMake and registers runtime, lifecycle/accounting, startup-failure, CLI-surface, signal, provenance lifecycle, build-provenance, interruption, symlink-rejection and common-platform contract tests (CTest 16 tests on the current worktree). CPU loop cost is synthetic and uncalibrated, so this is a measured software microbaseline, not application performance evidence or a hard-real-time claim.
- Every valid invocation creates a private, non-overwriting run bundle before opening outputs or launching work. `--bundle-output PATH` selects the exact new directory; otherwise a unique directory is created below the system temporary directory. The bundle starts with atomically published and synced `config.json` and `manifest.json`; the manifest is in `RUNNING` state and already contains the normalized-config SHA-256. Normal completion fsyncs output files, atomically changes the state to `PASS` or `FAIL`, records the exit code and aggregate trace-event/loss counts, and records SHA-256 through `/usr/bin/sha256sum` invoked directly without a shell. If that read-only utility or an artifact is unavailable, the digest remains null with an explicit reason. Interruption leaves the initial `RUNNING` manifest and any partial result for recovery; an existing bundle directory is never reused.
- Without `--task`, the positional job/work/period/deadline values define the original single task. Repeatable `--task` entries define independently varied task IDs, counts, periods, deadlines, phase offsets, static priorities, burst sizes and work costs; their counts must sum to positional `JOBS`. A burst group shares one scheduled release and groups repeat each task period. Declaration order then task sequence deterministically breaks equal-release generation ties; runtime FIFO/static-priority/EDF ties still use lock-serialized enqueue order.
- Schema version 2 records the exact task graph, seed rule, worker/queue/policy/trace capacity, inherited affinity, and the shared `clock_gettime(CLOCK_MONOTONIC)` wall-clock API plus `CLOCK_THREAD_CPUTIME_ID` worker clock. Raw rows retain the canonical terminal-outcome timestamp independently of the optional trace-terminal timestamp. Retained enqueue, dequeue, worker-start and terminal events also preserve event sequence, enqueue order, queue depth and active-worker snapshots. `observed_queue_depth_high_water` is the maximum retained trace snapshot: `TRACE_DISABLED` makes it unavailable and `TRACE_LOSS` makes it only a lower bound. Stage completeness remains explicit as `COMPLETE`, `TRACE_DISABLED`, `TRACE_LOSS`, `NOT_APPLICABLE_PRE_WORK` or `MISSING_UNEXPECTED`. Trace samples are taken while holding the runtime mutex, so their observer and lock overhead is included rather than subtracted.
- Synchronous handler return remains both work completion and result delivery in this in-process prototype. The rows and manifest state that no independent result-delivery event exists; they do not invent a delivery delay. Source commit and whole-repository dirty state are observed during CMake configure for contributing build-configuration changes and at the dependency-driven build edge for contributing source changes; they describe that binary, not the repository at run time. An unavailable Git commit or dirty-state observation is emitted as JSON `null`, and a later edit made without rebuilding is intentionally not attributed to the existing binary. Power mode, thermal summary, and clock uncertainty remain `UNKNOWN` unless a later platform-specific collector can observe them safely. CSV rows still go to stdout by default; `--csv-output PATH` mirrors them to the chosen file while summaries remain on stderr. The bundle always retains its own `result.csv`.

## Deliverables
Service API/interface doc, C++ framework/runtime code, deterministic test scripts, baseline/proposed measurements, ablation analysis, CI/CT result records, regression report, demo, P2-specific portfolio.
Implemented prototype paths are `include/sdv/`, `src/`, `tests/` and `tools/`; resource-manager integration, middleware adapters and AI admission are future work.

## Performance-first target
Primary candidate: critical service P99 completion latency and deadline miss rate at fixed offered workload, with output equivalence and AI throughput guardrail. Strong comparisons include static priority and EDF, not just FIFO. Secondary: jitter, gateway processing delay, equivalent-coverage regression test duration and recovery time. Profile scheduling, queuing, execution and resource contention separately before choosing optimization. Target ranges and evidence rules: [performance plan](../docs/performance-plan.md). Record actual issues and failed approaches in [troubleshooting](../troubleshooting/README.md).

## AGX-first execution scope (ADR-0002)
- AGX Linux is the primary P2 performance device. First use local services, virtual ECUs, synthetic control, health and optional TensorRT AI load on the same machine to profile CPU/GPU contention, queueing, scheduling and timing.
- Baseline FIFO, priority and EDF vs proposed runtime on **the same AGX configuration**; record nvpmodel/power, clocks, thermal state, build and middleware versions, task losses and AI throughput guardrail.
- AGX-local service/process crashes can test lifecycle/recovery logic but cannot prove independent ECU failover during AGX power or kernel failure. Physical Nano+MCU is a later optional network/fallback study.

## v0.2 research candidate
See [RESEARCH-DESIGN.md](RESEARCH-DESIGN.md): measured interference and slack-aware admission control for AI jobs, with bounded in-flight inference and age-aware goodput. Compare tuned fixed AI rates and simple feedback, not just FIFO, at equal control requirements. No assumption of arbitrary CUDA kernel preemption or certified real-time behavior. Explicitly separate software queue policy from OS scheduling.
