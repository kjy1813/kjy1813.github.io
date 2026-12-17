# RT-MLIR

**Deadline-aware GPU execution boundaries for edge AI, built around MLIR, CUDA, and a cooperative C++ runtime.**

This project investigates whether compiler-generated, independently executable output slices can give a host scheduler useful decision points between GPU kernel launches. The target is an NVIDIA Jetson AGX Orin (`sm_87`), initially using FP32 row-major GEMM. The project is a research prototype: CUDA stream priority is a hint, not in-flight preemption, and measured percentiles are not WCET guarantees.

The end goal is not only to integrate technologies, but to identify a concrete end-to-end problem, define and measure it, establish its cause, make a targeted change, and demonstrate the result. PREEMPT_RT/RTOS and AUTOSAR Adaptive are important final integration tracks after the GPU/compiler/runtime Core gates, not token demos or early shortcuts.

## Current status

**M0 feasibility artifacts and the bounded M1 hand-written CUDA/scheduling reproduction gate are complete.** On 2026-12-07, expanded K0–K3 boundary fixtures and all four Compute Sanitizer modes passed. The four-baseline HP/LP matrix has a 20-repetition follow-up (320 rows) across two LP shapes and two release offsets; see `reports/m1_scheduler_followup_20rep_2026-12-07.md`. A one-scenario Nsight Systems 2026.3.1 timeline and host event trace show HP dispatch between LP slices; see `reports/m1_completion_boundary_trace_2026-12-07.md`. Results remain workload-dependent: the large-shape/20-µs cell had lower observed HP response with slicing, but about 4.54× the FIFO CUDA stream span; the small-shape/100-µs negative control showed no HP response benefit. These results are exploratory, not general performance estimates. AISA service impact was not measured, and no WCET/hard-real-time claim is made. M2 has not started; LLVM/MLIR/NVVM/CUDA compatibility must be decided first.

| Area | State | Evidence boundary |
|---|---|---|
| Environment / feasibility | Documented | Host-specific snapshot; re-check before hardware work |
| K0 vector add | Implemented | One encoded GPU correctness fixture passed |
| K1 naive GEMM | Implemented | Nine encoded boundary/irregular GPU shapes passed |
| K2 tiled GEMM | Implemented | Same nine shapes, including exact/tail boundaries |
| K3 naive row-sliced GEMM | Implemented | Applicable counts from 1/2/4/8/16/17/18/37 across tested M values passed |
| K2-matched tiled row-sliced GEMM | Implemented | Same expanded slice matrix passed |
| Host contracts | Implemented | CTest validates declared capacities, ranges, Grid Y and row partitions |
| Host scheduler core | Implemented | Deterministic logical-time model only; not a CUDA scheduler |
| CUDA completion integration | Device path, completion-boundary dispatch, CUDA priority-stream baseline, and one Nsight/host event trace exercised | Two LP shapes/release offsets, 20 repetitions per cell; profiler timeline is one fixed-sliced scenario only |
| GPU correctness / Compute Sanitizer | Encoded cases passed; memcheck/racecheck/synccheck/initcheck clean | Coverage limited to encoded fixtures and kernels |
| GPU timing / Nsight | Exploratory CPU/CUDA event timing across four baselines; one Nsight Systems 2026.3.1 trace captured | 320 follow-up rows, one profiled trace scenario; no AISA impact monitoring; no WCET claim |
| MLIR pass / NVVM codegen | Not started | Behind M1/Core gates and toolchain compatibility decision |
| Cost model / adaptive runtime | Not started | Later milestone |
| PREEMPT_RT / AUTOSAR / SPE FreeRTOS | Important final integration tracks | Defer implementation until Core gates; system changes need approval |

The M1 completion statement applies only to the bounded hand-written CUDA/scheduler reproduction gate. Do not describe its host model as GPU evidence, generalize beyond tested shapes/trials, or call the project hard real-time, WCET-proven, certified, or generally faster.

## Portable project dossier

For a complete handoff that does not depend on this conversation or access to the Jetson, start at [`docs/dossier/README.md`](docs/dossier/README.md). It indexes the project history, decisions, errors and recoveries, evidence boundaries, reproduction commands, and source tree. Historical reports are retained as dated snapshots; the dossier identifies which newer records supersede them.

Portable before/after source snapshots and the project-only commit/diff archives are stored under [`history/`](history/README.md). They complement, and do not replace, the published branch's commit history.

## Research question

Can an MLIR legality-aware pass generate independent GPU output-row slices, and can a host runtime dispatch one slice at a time so a newly ready high-priority request can be selected at the next completion boundary, while quantifying the resulting latency/throughput trade-off against fair baselines?

The central contribution is not merely a CUDA kernel or a JSON slice plan. The eventual compiler path must show meaningful input/output IR, legal independent launch boundaries, generated GPU code/binary, numerical equivalence, and a runtime that controls actual launch timing. Until that is achieved, describe the work as the CUDA and host-runtime foundation.

## Architecture and ownership

```text
MatMul IR / shape metadata
        |
        v
MLIR dependency + alias + shape analysis
        |
        v
slice legality + variant generation + execution manifest   [M2+, not started]
        |
        v
independent CUDA kernels / variants                         [K0-K3 references exist]
        |
        v
host request queue -> one-in-flight dispatcher -> CUDA completion tracker [experimental; service integration incomplete]
        |
        v
trace, response/deadline outcomes, throughput and GPU timeline [small exploratory trace; Nsight/broad metrics absent]
```

- **Compiler:** dependency and alias analysis, slice legality, generated variants, binary/manifest metadata.
- **Runtime:** admission, ready queue, priority/deadline policy, one-slice dispatch, completion tracking, memory lifetime and trace.
- **CUDA/driver:** actual asynchronous launch and completion. The host must not mark a request complete merely because a launch API returned success.
- **Linux:** schedules CPU threads; it does not make GPU kernels hard real-time.
- **Important final integrations:** PREEMPT_RT Linux, AUTOSAR Adaptive, and the SPE Cortex-R5/FreeRTOS are substantial planned outcomes. Keep them behind the compiler/runtime Core gates and treat each as a problem-discovery, implementation, and measured-validation track.

## Repository map

| Path | Purpose |
|---|---|
| `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` | Single source of truth for scope, gates, safety, and acceptance criteria |
| `AGENTS.md` | Repository-specific operating and hardware-safety constraints |
| `kernels/include/rtmlir/kernels.cuh` | CUDA kernel views, capacities, row ranges, launch contracts |
| `kernels/reference/contracts.cpp` | Host validation, checked tensor extents, `sm_87` Grid Y guard, row partition helper |
| `kernels/reference/` | K0-K3 reference kernels and the matched tiled-sliced baseline |
| `kernels/tests/host_contracts.cpp` | GPU-free input, grid and row-partition contract tests |
| `kernels/tests/cuda_correctness.cpp` | Opt-in GPU correctness harness; launches kernels only with `--gpu` |
| `kernels/tests/test_support.hpp` | Deterministic CPU reference and provisional error reporting |
| `runtime/include/rtmlir/runtime/serial_dispatcher.hpp` | CUDA-independent dispatcher API and tokens |
| `runtime/serial_dispatcher.cpp` | FIFO/fixed-priority one-in-flight selection and completion transitions |
| `runtime/cuda_completion.cpp` | CUDA event status adapter that advances or fails the matching dispatcher request |
| `runtime/include/rtmlir/runtime/cuda_completion.hpp` | CUDA event and dispatcher-completion status types |
| `runtime/tests/cuda_completion_tests.cpp` | Host checks for completion classification and stale/error transitions |
| `runtime/tests/scheduler_gpu_experiment.cpp`, `runtime/tests/scheduler_gpu_trial.cpp`, `runtime/tests/priority_stream_trial.cpp` | Opt-in FIFO/host-priority/CUDA-priority/fixed-slice trials; `--repetitions N` controls repeat count; not part of CTest |
| `runtime/tests/priority_stream_trial.cpp` | CUDA low/high-priority stream baseline for the same trace; priority remains a hint, not preemption |
| `runtime/tests/gpu_trial_support.hpp`, `runtime/tests/gpu_trial_support.cpp` | Shared device GEMM buffer and CUDA timing-event test support |
| `runtime/include/rtmlir/runtime/logical_replay.hpp` | Unitless host scenario and event types |
| `runtime/logical_replay.cpp` | Deterministic event replay; no clocks or CUDA calls |
| `runtime/tests/scheduler_tests.cpp` | Host-only scheduling semantics tests |
| `docs/M1_plan.md` | Current M1 implementation and exit gates |
| `docs/dossier/README.md` | Portable dossier index for project context, history, failures, evidence, reproduction, and file map |
| `docs/problem_discovery_and_improvement.md` | Required problem-to-evidence-to-solution loop for GPU, RTOS, AUTOSAR, and SPE tracks |
| `docs/advanced_algorithm_kernel_research_plan.md` | Proposed K4 2D tile slicing, DATS, SA-LLF, QAPS, SHMP, and cross-layer experiment plan |
| `docs/container_workflow.md` | Approved project-container build/test workflow |
| `docs/PLATFORM_COMPAT.md`, `DEPENDENCIES.md` | Platform and dependency constraints/open compatibility questions |
| `docs/related_work_matrix.md`, `docs/novelty_risk.md` | Related-work map and unproven novelty risks |
| `reports/environment_report.md`, `reports/feasibility.md` | Host environment snapshot and feasibility findings |
| `reports/m1_kernel_implementation.md` | Kernel, host model, build evidence and M1 limitations |
| `reports/m1_cuda_completion_adapter_2026-12-07.md` | Completion adapter development notes; superseded by later device evidence |
| `reports/m1_gpu_completion_and_correctness_2026-12-07.md` | Device properties and bounded GPU correctness/completion evidence with limitations |
| `reports/m1_gpu_boundary_matrix_2026-12-07.md` | Expanded tile/tail/slice correctness matrix and four sanitizer results |
| `reports/m1_scheduler_experiment_2026-12-07.md`, `reports/m1_scheduler_gpu_raw_2026-12-07.csv` | Historical two-policy fixed-trace pilot and its raw rows |
| `reports/m1_scheduler_4baseline_experiment_2026-12-07.md`, `reports/m1_scheduler_4baseline_raw_2026-12-07.csv` | Historical 12-row four-policy comparison including CUDA priority streams |
| `reports/m1_scheduler_matrix_experiment_2026-12-07.md`, `reports/m1_scheduler_matrix_raw_2026-12-07.csv` | Two-shape/two-release/five-repetition matrix across the same four policies |
| `reports/m1_scheduler_followup_20rep_2026-12-07.md`, `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv` | Pre-registered 20-repetition follow-up (320 rows), analysis, and clean data-only CSV |
| `reports/m1_scheduler_matrix_followup_stdout_2026-12-07.log` | Exact full stdout transcript, including correctness messages and the raw CSV section |
| `reports/m1_scheduler_followup_analysis.py` | Reproducible DuckDB/NumPy validation and descriptive statistics for the 320-row matrix |
| `reports/m1_completion_boundary_trace_2026-12-07.md`, `reports/m1_completion_boundary_trace_raw_2026-12-07.csv` | One-trial host-observed CUDA-event completion/dispatch trace; not a profiler timeline |
| `reports/m1_completion_boundary_nsys_2026-12-07.nsys-rep`, `reports/m1_completion_boundary_nsys_gpu_trace_cuda_gpu_trace.csv` | Nsight Systems 2026.3.1 GPU kernel timeline for that same trace run |
| `reports/next_actions_after_review.md` | Review findings, resolved host-side work and ordered next steps |
| `log.md` | Shared collaborator log; read the latest GitHub copy before work |

## Kernel/API contracts

- GEMM is FP32 row-major: `C[M,N] = A[M,K] * B[K,N]`.
- Row slices cover disjoint output row intervals and each slice performs the full K reduction. K-axis partitioning and partial-sum merging are out of scope for this baseline.
- `VectorAddView` and `GemmView` carry element capacities. These catch undersized *declared* extents; they cannot prove pointer provenance, true allocation size, device accessibility, or aliasing. Callers must provide device-accessible, non-overlapping allocations with truthful capacities.
- The current Grid Y check is fixed to the project's `sm_87` launch geometry (16 rows/block and 65,535 Y blocks). If other architectures or launch geometries are supported, replace this constant contract with validated device limits.
- `partition_rows(M,S)` accepts only `M > 0` and `1 <= S <= M`; generated non-empty intervals should cover `[0,M)` exactly once.
- `max_normalized_error` is intentionally not called relative error because its denominator is floored near zero. Current tolerance remains provisional until actual GPU correctness evidence exists.

## Host-only scheduler model: interpretation

`SerialDispatcher` admits request plans and issues at most one `DispatchToken` at a time. Slice progress advances only after a matching completion token. Policies are FIFO and fixed priority; fixed priority only chooses the next request after the current slice finishes. It cannot preempt the active slice.

`replay_logical` reuses an immutable arrival trace across three host scenarios: FIFO unsliced, fixed-priority unsliced, and fixed-priority fixed-sliced. Logical time and slice costs are unitless scenario values. Same-time arrivals are admitted after completion and before the next dispatch; stable input order breaks equal-priority ties. A `modeled_deadline_miss` is a result of the scenario arithmetic only.

This model validates deterministic queue and slice-boundary semantics, not CUDA launches, CUDA Events, stream priorities, driver queueing, real response times, performance, or hardware deadline misses. Do not convert its ticks into microseconds or use its results as measured evidence. The future CUDA completion adapter must call `complete(token)` only after real event/query completion.

## Problem-to-improvement method

Every major GPU/runtime, PREEMPT_RT, AUTOSAR, and SPE task should follow an evidence loop: reproduce an observable issue, define the affected path and metric, capture a baseline, distinguish root-cause hypotheses, implement one bounded intervention, and compare it against the same workload with correctness and non-regression checks. Preserve negative results and uncertainty; do not claim a fix from code presence alone. See [`docs/problem_discovery_and_improvement.md`](docs/problem_discovery_and_improvement.md) for the issue-record template and track-specific examples.

## Build and GPU-free verification

Use the existing project development container from this repository root. Do not start a competing container or invoke the GPU correctness path while `aisa-vla-orin` is active.

```bash
docker compose --project-name containers --file containers/compose.yaml exec dev \
  cmake -S /workspace -B /tmp/rt-mlir-m1-build -G Ninja \
  -DCMAKE_CUDA_ARCHITECTURES=87
docker compose --project-name containers --file containers/compose.yaml exec dev \
  cmake --build /tmp/rt-mlir-m1-build --parallel 1
docker compose --project-name containers --file containers/compose.yaml exec dev \
  ctest --test-dir /tmp/rt-mlir-m1-build --output-on-failure
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /tmp/rt-mlir-m1-build/rtmlir_scheduler_tests
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /tmp/rt-mlir-m1-build/rtmlir_cuda_correctness --help
```

The last command prints usage only. `rtmlir_cuda_correctness --gpu` launches kernels and is **not** part of the safe default validation. A successful compile proves code generation for the target; it does not prove device runtime compatibility or numerical correctness.

## Hardware safety and evidence rules

1. Before building or benchmarking on the Jetson, re-check the live environment. Before any GPU query or launch, obtain a safe non-conflicting test window; never stop, alter, or compete with the active `aisa-vla-orin` workload.
2. No privileged container, host networking, host package changes, CUDA/driver/kernel/JetPack upgrade, boot/power-mode/Device-Tree/SPE firmware operation, or reboot without explicit approval and a rollback plan.
3. Keep `/home/junyeong/sig_project/` as the working source. `/home/junyeong/kjy1813.github.io/SIG_compiler_project/` is a separate website-repository mirror; stage only the project folder when publication is explicitly requested and preserve unrelated website changes.
4. Do not modify `log.md` unless explicitly asked. When asked to update it, append a KST timestamp, summary, status and evidence boundary to the latest remote copy; never replace it with the local snapshot.
5. Record facts, assumptions, host-model outcomes and GPU measurements separately. Never invent measurements, novelty, certification, WCET, or hard-real-time guarantees.

## Ordered next work

### M1, after a safe GPU window

1. Confirm existing workloads are not affected and query actual device/driver properties, including compute capability, SM count, Grid limits and stream-priority range.
2. Run K0 then K1/K2/K3 and the tiled-sliced baseline on small and non-aligned shapes; verify outputs and completion errors. Include tile-tail and boundary cases.
3. Run Compute Sanitizer memcheck/racecheck/synccheck only after basic correctness passes.
4. Implement the CUDA completion adapter and CPU monotonic/CUDA Event timing; do not treat launch return as completion.
5. Reuse one fixed arrival trace to compare B0 FIFO unsliced, B1 CUDA priority unsliced, B2 host fixed-priority unsliced, and B3 fixed-priority fixed slicing. Capture real timeline evidence and both positive and negative trade-offs.
6. M1 is complete only when device correctness, observed launch-boundary selection, sanitizer evidence, trace/timing, and raw reproducible data meet the specification.

### M2 and later

- Do not begin the MLIR pass until Core/M1 gates pass and an LLVM/MLIR/NVVM/CUDA compatibility decision is evidence-based and pinned.
- M2 must include actual IR before/after, legality and negative tests, generated independent launch boundaries, binary/manifest linkage and GPU correctness.
- Cost-aware/adaptive scheduling is M3. PREEMPT_RT (M4), AUTOSAR Adaptive (M5), and SPE FreeRTOS (M6) are important final integration tracks, not disposable extras, but remain gated by Core evidence and their feasibility/approval rules.

## Reading order for an AI collaborator

1. This README for the compact map and current evidence boundary.
2. `AGENTS.md` for non-negotiable workspace and host-safety rules.
3. `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` for the authoritative milestone order and acceptance gates.
4. The latest GitHub `SIG_compiler_project/log.md` entry for collaborator changes. The local `log.md` may lag.
5. `docs/M1_plan.md`, `reports/m1_kernel_implementation.md`, then `reports/next_actions_after_review.md` before changing M1.
6. `docs/problem_discovery_and_improvement.md` for how to identify, define, solve, and validate a project problem.
7. `docs/advanced_algorithm_kernel_research_plan.md` for the proposed original algorithms, CUDA kernel extension, experiment groups and M4–M6 research gates. Treat these as proposals until implemented and measured.
8. `reports/ai_handoff_2026-12-06.md` for a detailed continuation snapshot and open decisions.

When handing work off, identify exactly which source/test was changed, which command was run, whether it executed on host or GPU, and what remains unverified. Continue in Korean unless the user asks otherwise.

## Follow-up research projects — planned after RT-MLIR (2026-12-17 KST)

The four directories below contain detailed standalone project plans, not implemented code. They are inactive until the parent RT-MLIR M0–M7 exit evidence is reviewed and the user authorizes follow-up work. Keep the existing milestone order and all host/GPU safety rules. The plans use civilian automotive convenience and non-actuating industrial monitoring/inspection fixtures only; they are general software-engineering portfolio work, not simulations or development of weapons or military operations.

| ID | Plan | Scope and differentiator |
|---|---|---|
| E1 | [Real-Time Embedded Middleware](01_real_time_embedded_middleware/README.md) | Display-only industrial telemetry; C++ bounded state store, data-quality accounting, DDS QoS comparison |
| E2 | [System Integration & Verification](02_system_integration_verification/README.md) | Offline industrial equipment fixtures; ICD/SRS/SDD/STD, change impact graph, boundary test generator, evidence validator |
| E3 | [Mixed-Criticality SDV Platform](03_mixed_criticality_sdv_platform/README.md) | Non-safety automotive convenience software; resource interference characterization and bounded profile selection, read-only service contract |
| E4 | [Resource-Constrained Edge AI Compiler](04_resource_constrained_edge_ai_compiler/README.md) | Offline manufacturing surface inspection; memory planning, layout cost model, precision validation |

Recommended order E1 → E2 → E3 → E4; review and activate only one at a time. E1 supplies optional versioned sample contracts for E2; E3 can reference validated parent/E1/E2 interfaces and the separate Car SDV/E/E project without duplicating its mapping/scheduling modules; E4 reuses validated RT-MLIR compiler infrastructure without redeveloping DATS. Each project has its own future build and artifact paths. Do not add these projects to the parent CMake or start implementation automatically. Each plan includes explicit research hypotheses, proposed direct development, baselines, acceptance gates, documentation and source references. Novelty, actual improvement and hardware feasibility are unproven. Job requirements should be checked against official postings at application time; no company-specific internal defect or production requirements are asserted.
