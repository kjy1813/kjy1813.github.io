# Backlog

Status values: PLANNED, IN_PROGRESS, BLOCKED, REVIEW, VERIFIED. Tasks begin PLANNED; record active owners, branches, scope and blockers in the claim table before work.

| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| CP-01 | P0 | Inventory hardware and toolchains | — | versioned environment record |
| CP-02 | P0 | Workload, interfaces, clock model | CP-01 | reviewed schema and clock error plan |
| CP-03 | P0 | Virtual ECU simulator and repeatable baseline | CP-02 | fixed-seed runs, unit tests |
| CP-04 | P1 | Optional MCU RTOS/physical CAN expansion (decision gated) | CP-03, CP-05 | justification, bill of materials, isolated bench trace if approved |
| CP-05 | P0 | Timestamp and benchmark collection | CP-03 | documented clock and loss accounting |
| EE-01 | P0 | Distributed, Domain, Zonal models | CP-02 | equivalent workload and topology diagrams |
| EE-02 | P0 | Function graph, hard constraints, manual baseline | EE-01 | constraint validator with infeasible cases |
| EE-03 | P0 | Greedy + MILP mapping optimizer | EE-02 | comparison on same instances, solver gap |
| EE-04 | P0 | Network and architecture verification | EE-03, CP-05 | measured/modelled results distinguished |
| EE-05 | P1 | AGX local process failure recovery; physical ECU fallback only if extended | EE-01, SW-02 | simulated fault-domain limitation and test report |
| SW-01 | P0 | Versioned vehicle service contract | CP-02 | contract tests |
| SW-02 | P0 | Service gateway/middleware lifecycle | SW-01, CP-03 | restart and invalid/stale input tests |
| SW-03 | P0 | FIFO/static priority/EDF baselines | SW-02, CP-05 | same workload and queue semantics |
| SW-04 | P0 | Adaptive mixed-criticality runtime | SW-03 | ablation and deadline/AI trade-off |
| SW-05 | P0 | Automated integration/regression test harness | SW-02 | repeatable pass/fail reports |
| SW-06 | P1 | AGX AI workload and local service failure recovery | SW-04 | controlled same-AGX contention and recovery evidence |
| SW-07 | P2 | OTA/rollback sandbox prototype | SW-05 | version compatibility and rollback tests |
| DOC-01 | P0 | Safety requirements and traceability | CP-02 | reviewable requirement-to-test matrix |
| DOC-02 | P0 | Two distinct technical reports and demo | EE-04, SW-05 | results linked to raw evidence |
| DOC-03 | P1 | Literature/standards review | — | sources, versions, limits recorded |

## Claim template
ID / owner / start timestamp KST / branch / files / status / blocker / expected evidence. Update this table or add an adjacent task note before starting.

## Active claims
| ID | Owner / tool | Start (KST) | Branch | Scope / target files | Status / blocker | Expected evidence |
|---|---|---|---|---|---|---|
| AGX-01 / CP-01 | Hephaestus (OpenCode) | 2026-12-11 22:48 KST; continuation 23:11 KST | `sdv/AGX-01-inventory` | `README.md`, `agent-records/environment/`, `agent-records/sessions/`, `troubleshooting/`, `STATUS.md`, `BACKLOG.md`, `log.md`, `agent-records/handoff/LATEST.md` | IN_PROGRESS; PR #1 MERGED. Board revision/JetPack unknown; CMake absent at inventory time. NVCC command-scoped workaround verified; no persistent PATH change. CAN driver exists but controllers STOPPED and physical transceiver readiness unknown. | Sanitized environment/session evidence, reproducible command outcomes, truthful project status, explicit unresolved hardware/toolchain decisions |
| CP-02 contract | Hephaestus (OpenCode) | 2026-12-11 23:30 KST; continuations 2026-12-12 | `sdv/CP-02-contract-proposal` | Contract, system design, validation and run-evidence schema | VERIFIED: owner-approved directions reviewed and PR #2 merged to `main` as `6a1664f`; synthetic numeric values remain configurable/unmeasured. | Reviewed CP-02 schema, clock uncertainty plan, and sanitized run-record template |
| R-01 core / CP-03 prep | Hephaestus (OpenCode) | 2026-12-12 00:36 KST; continued 2026-12-13 | `sdv/R-01-workload-core` | `common-platform/include/cp02/`, `src/`, `tests/`, `tools/`, CMake/CTest, experiment/session records | IN_PROGRESS; normal merge `43c4f13`; PR #3 remains OPEN against main (see live PR ref). Implementation source commit `bffb567`. Original 26 checks and contract-negative driver pass. TTL/run-ID/C++17 boundaries are covered. Baseline CSV hash correction was pushed in `7bdb939`; summary hash correction was pushed in `451acaf`. Final context audit at `7ae4f35` verified all seven artifact hashes and found no current stale local/pending claims; no CSVs or measurements changed. Goal/core/QA/context checks pass; security remains INCONCLUSIVE and no GitHub approval exists. A bounded runtime/signal prototype is in PR #5; calibrated costs and application-level baseline remain pending. | Obtain independent PR #3 review; complete PR #5 review; calibrate application costs and clock uncertainty; repeat matched baseline and tracing experiments before optimization claims |
| SW-03 runtime diagnostic | Hephaestus (OpenCode); Sisyphus-Junior (OpenCode) | 2026-12-14 02:05 KST (measurement); continued 07:45 KST; provenance work 20:47 KST-2026-12-17 21:56 KST; contention continuation 2026-12-17 22:36-22:51 KST; build-provenance fix 23:29-23:39 KST; evidence-integrity fix 23:50-2026-12-18 00:05 KST; scheduler-conflict assertion claim 2026-12-18 02:14 KST | `sdv/SW-03-runtime` | `sdv-integration/tests/runtime_scheduler_tests.cpp` plus scoped session/tracking records; strengthen the existing one-worker gate with observable three-pending state and FIFO/static-priority/EDF conflict choices. No production runtime or benchmark change. | REVIEW; local schema v2 has explicit task graphs/bursts, one monotonic API, separate canonical/trace terminal times, retained queue/event telemetry and loss-labeled high-water. The scheduler conflict fixture now passes with all three pending and FIFO A/static B/EDF C. Configure/build provenance covers source and both contributing CMakeLists with clean/dirty/unknown/no-op cases. Strict build and CTest 16/16 pass; short functional QA only. No AGX benchmark; PR #5 unchanged remotely. | Lead inspection, then sequential controlled AGX comparison only after acceptance; original 200/200-late run remains unchanged |
| SW-03 same-release batch admission | Sisyphus-Junior (OpenCode) | 2026-12-18 06:10-06:21 KST | `sdv/SW-03-runtime` | `sdv-integration` runtime API/implementation, deterministic tests, baseline-runner CLI/config/manifest recording, and scoped documentation/session records. Opt-in exact-scheduled-release batching only; preserve per-job default and all prior experiment evidence. | REVIEW / NOT_SYNCED at base `6ad25b5`; expected compile and CLI RED reproduced, strict build and CTest 18/18 passed, and default/batch CLI functional QA passed. No benchmark, AGX run, SIG/CAN/kernel/power change, commit, push or merge. | Lead inspection and source commit before any fair paired AGX run; [session](agent-records/sessions/20261218-061008-KST-SISYPHUS-SW-03-BATCH-ADMISSION.md) records atomic visibility, EDF, mixed/invalid, partial queue-full, duplicate, TTL, trace-loss and exactly-once evidence |
| AGX-01 CUDA runtime smoke | Sisyphus-Junior (OpenCode) | 2026-12-18 07:58-08:07 KST | `sdv/SW-03-runtime` | Standalone `common-platform/tools/cuda_runtime_smoke.cu`, reproducible documentation, sanitized CUDA/TensorRT inventory and scoped session/experiment/tracking records. Compile output only under `/tmp/opencode`; no benchmark or persistent environment change. | REVIEW / NOT_SYNCED at base `71fa73c`; NVCC 13.2 sm_87 compile and kernel run exited 0 with 256/256 exact results; intentional CUDA error recognized. TensorRT 10.16.2 native runtime libraries found, but headers/dev packages/trtexec unavailable. No install, power/clock/kernel/network/CAN change, performance comparison, commit or push. | [Run](agent-records/experiments/2026-12-18/RUN-20261218-075822-AGX-CUDA-RUNTIME-SMOKE/summary.md) preserves exact source/build hashes, compiler command/version, exits, result counts/checksum, failure paths and separate TensorRT native inventory; lead inspection/commit pending |
| AGX-01 CUDA smoke review fixes | Sisyphus-Junior (OpenCode) | 2026-12-18 08:18-08:26 KST | `sdv/SW-03-runtime` | `cuda_runtime_smoke.cu` failure handling plus the existing CUDA run's manifest/checksum/summary, a timestamped continuation session and tracking records. Preserve prior measured values and hashes while adding post-fix evidence. | REVIEW / NOT_SYNCED at base `71fa73c`; exact `cudaErrorInvalidValue` and cleanup-failure propagation implemented. Post-fix NVCC sm_87 compile, actual kernel/error/CLI paths passed with unchanged result values. Both temporary binaries were removed and portable checksums passed 6/6. No benchmark, system change, commit or push. | [Review session](agent-records/sessions/20261218-081827-KST-SISYPHUS-AGX-CUDA-REVIEW-FIXES.md) and evidence revision 2 preserve original/post-fix source and local-only binary hashes, actual exits/results, portable audit and limitations; lead inspection pending |
| R-07 AGX CPU/GPU contention characterization | Sisyphus-Junior (OpenCode) | 2026-12-18 campaigns/correction; scheduler-control continuation 2026-12-19 02:50-03:08 KST | `sdv/SW-03-runtime` | Preserve all campaigns; require actual scheduler intervals before overlap classification; diagnose collection capability without install or security changes. | BLOCKED / `FAIL_SCHEDULER_DATA_ABSENT` plus `NO_CONTENTION_GATE` / NOT_SYNCED. Original overlap counts remain superseded. The bounded direct-process control retained CUDA/NVTX but no `SCHED_EVENTS`; Nsight reports failed context-switch configuration and absent scheduling despite process-tree status `OK`. No privilege/settings change or proxy overlap proof. Both prior effect arms remain below frozen thresholds; adaptive prerequisite is not met. | [Control](agent-records/experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/summary.md), [TS-SW-002](troubleshooting/TS-SW-002-nsight-process-tree-scheduling-absent.md), and [correction](agent-records/experiments/2026-12-18/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE/LATEST-CORRECTION.md); owner/lead decision before any privileged protocol |
| SW-03 bounded release-aware CPU scheduling | Sisyphus-Junior (OpenCode) | implementation/review 12:37-14:05; earlier comparison/correction 14:33-15:22; telemetry 18:06-18:35; study 18:46-19:00; correction 19:03-19:18 KST | `sdv/SW-03-runtime` | Runtime policy/API/tests plus preserved archives and append-only experiment corrections. | REVIEW / NOT_SYNCED at base `0bad496`; latest revision preserves 93/93 bundles and 2,850 identities but corrects dispatch classification, floor-index quantiles, order/trace derivations, method-specific phase imbalance, forecast scope, all-task guard tradeoffs, and source/binary reproducibility. | Lead uses [correction revision 1](agent-records/experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/corrections/rev-001/README.md) only; no causal, OS-scheduler, ranking/equivalence, application/WCET, feasibility or hard-real-time claim |
| SW-03 nonpreemptive boundary sweep | Sisyphus-Junior (OpenCode) | 2026-12-20 01:37-01:57 KST | `sdv/SW-03-runtime` | CPU-only calibration and fixed offset/guard/estimate/trace controls; records only, no runtime source change. | BLOCKED / NOT_SYNCED: process 81 hit preregistered estimate-feasibility failure after 80 passes; repetitions 2-3 unattempted; retained binary lacks current no-ready telemetry schema. | [Partial archive](agent-records/experiments/2026-12-20/RUN-20261220-013722-SW03-BLOCKING-BOUNDARY/summary.md); rebuild/hash current source and preregister a new run rather than continuing or tuning this archive |
| SW-03 source-current CPU boundary retry | Sisyphus-Junior (OpenCode) | 2026-12-21 00:43-00:49 KST | `sdv/SW-03-runtime` | Fresh binary/source hashes, serial CTest, fixed-work calibration, preregistered EDF/fixed/release/cost matrix and no-ready telemetry; records only. | BLOCKED / NOT_SYNCED: 15/15 calibration processes passed, but the frozen p95 feasibility gate found C estimate + guard 85,064 ns beyond deadline; zero study processes launched and no threshold changed. | [Blocked archive](agent-records/experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/summary.md); lead must choose a new workload/deadline/cost rule and new preregistration, never continue this run |

2026-12-18 01:08 KST continuation: source commits are local and mixed/reverse-order AGX diagnostics are archived under `agent-records/experiments/2026-12-18/`; the preceding row preserves its earlier session-time status. Static/EDF made non-FIFO selections in the reverse workload, but priority and deadline order agree. Combined runtime/E/E source overlay CTest passed 26/26. Next: push scoped evidence, obtain independent review, and evaluate conflicting orders and tracing/thermal controls; no scheduler-ranking or causality claim.

## Performance and troubleshooting workstream (initial PLANNED)
| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| PERF-01 | P0 | Profile/freeze credible baselines and select primary KPI per track | CP-03, EE-02, SW-03 | versioned benchmark, workload and baseline trace |
| PERF-02 | P0 | E/E optimization and root-cause evidence | PERF-01, EE-03 | feasibility checked, strong baseline comparison, measured/modelled distinction |
| PERF-03 | P0 | SDV runtime optimization and ablation | PERF-01, SW-04 | latency/misses and AI throughput jointly reported |
| PERF-04 | P0 | Regression, repeatability and resume evidence review | PERF-02, PERF-03 | raw runs, uncertainty, guardrails, verified or explicitly unverified claim |
| TS-TRACK | P0 | Continuous troubleshooting and failed-attempt documentation | — | issue index, reproducible symptoms, tested fixes, regression evidence |

## AGX-first mandatory/optional decisions
| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| AGX-01 | P0 | AGX environment inventory (JetPack/L4T, compiler, CUDA/TRT, power/clock modes, CAN/ethernet) | — | reproducible environment manifest, verified commands |
| AGX-02 | P0 | AGX-only multi-process virtual ECU + service baseline | AGX-01, CP-02 | fixed-seed integration traces and benchmark repeatability |
| AGX-03 | P0 | AGX-only E/E and SDV performance improvement runs | AGX-02, PERF-01 | paired baseline/proposed evidence for each track |
| EXT-01 | P2 | Optional Orin Nano physical zone gateway | AGX-02, AGX-03 | justified expansion ADR and cross-node measurements if approved |
| EXT-02 | P2 | Optional MCU/RTOS + CAN transceiver | AGX-02, AGX-03 | justified expansion ADR, isolated physical CAN/RTOS report if approved |
| EXT-03 | P2 | Optional PC scenario/CI throughput | AGX-02 | only if measurable productivity or scenario capacity benefit |

## Detailed research work packages (all PLANNED)
| ID | P | Work | Depends | Acceptance |
|---|---|---|---|---|
| R-01 | P0 | Canonical workload graph, signals, scenario config and train/holdout split | AGX-01, CP-02 | deterministic fixtures, independent semantic oracle |
| R-02 | P0 | Instrumentation: absolute releases, completion, queue, sequence, CPU/GPU metrics | R-01 | timestamp/loss accounting tests, overhead study |
| R-03 | P0 | P1 nominal and robust cost evaluator, independent feasibility validator | R-01 | tiny exhaustive oracle, invalid-input tests |
| R-04 | P0 | P1 manual, greedy, nominal/robust solver baselines | R-03 | feasible status and solver bound/time evidence |
| R-05 | P0 | P1 scenario-aware local search / optional incremental repair | R-04, R-02 | same objective/budget, held-out tests, ablation |
| R-06 | P0 | P2 periodic workload, FIFO/priority/EDF/default OS | R-01, R-02 | reproducible queue and release traces |
| R-07 | P0 | P2 interference characterization (CPU/GPU/EMC, thermal, lock/queue) | R-06 | controlled interventions and TS evidence |
| R-08 | P0 | P2 fixed-rate Pareto baseline and adaptive admission prototype | R-07 | bounded in-flight, freshness, hysteresis, guardrail tests |
| R-09 | P0 | P2 end-to-end regression/negative scenarios | R-08 | no unexplained loss, goodput/misses jointly reported |
| R-10 | P1 | Cross-track 2×2 experiment, P1 mapping × P2 policy | R-05, R-09 | interactions, no double counting |
| R-11 | P0 | Independent conclusion and reproducible portfolio review | R-05, R-09 | owner decision, counterexamples, evidence register |
| R-12 | P1 | Optional physical Nano or MCU study | AGX-03 | separate evidence and justified expansion |
Detailed acceptance, sequence and scope cuts: docs/implementation-plan.md. R-IDs refine CP/EE/SW/PERF tasks, not extra parallel work.

## Continuous documentation gate
Every AGX task must include a timestamped session record, reproducible evidence or explicit NOT_RUN/BLOCKED reason, TS/ADR links when applicable, and a handoff. See agent-records/README.md. This is an acceptance criterion for existing tasks, not an additional implementation milestone.
