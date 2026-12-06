# AI Handoff: RT-MLIR Project Snapshot

> **2026-12-07 update:** An approved short GPU correctness run passed the encoded small fixtures. See `reports/m1_gpu_correctness_2026-12-07.md`. This later evidence supersedes the historical “not run” statements below only for those exact fixtures. M1, sanitizer, scheduling and performance remain unverified.

> **2026-12-07 later update:** Sanitizer checks and a three-pair HP/LP completion-boundary experiment were also run. See `reports/m1_gpu_completion_and_correctness_2026-12-07.md`, `reports/m1_scheduler_experiment_2026-12-07.md`, and its raw CSV. Nsight did not run because of toolkit mismatch; AISA impact remains unmeasured. The snapshot below is historical.

**Snapshot date:** 2026-12-06 KST  
**Working source:** `/home/junyeong/sig_project/`  
**Purpose:** let a new AI collaborator understand the objective, current implementation, evidence boundaries, safety constraints, and next useful work without relying on unstated chat history.

## 1. One-paragraph project summary

RT-MLIR studies compiler-generated GPU scheduling boundaries for deadline-sensitive edge inference on Jetson AGX Orin. The initial operation is FP32 row-major GEMM. The desired end state is an MLIR pass that proves output-region slicing legal, emits independent variants/launch descriptors and GPU code, plus a C++ runtime that admits requests and dispatches one completed slice at a time according to priority/deadline state. This is cooperative scheduling at independently executable kernel boundaries, not hardware preemption. Performance, novelty, WCET, hard-real-time behavior and automotive certification are unproven and must not be claimed.

**User's final-product direction:** make PREEMPT_RT/RTOS and AUTOSAR Adaptive substantial, problem-driven final integration tracks, not token demos or expendable appendices. Still implement them after the GPU/compiler/runtime Core gates. The project must identify real problems, define and measure them, establish root causes, try targeted fixes, and show meaningful before/after outcomes with correctness and non-regression checks. See `docs/problem_discovery_and_improvement.md`.

## 2. Repository/workspace facts

- Work only in `/home/junyeong/sig_project/`. The source worktree is on `main` and has no project commits; the source files appear as untracked. Do not claim a source-worktree commit hash or configure guessed author data.
- The website repository at `/home/junyeong/kjy1813.github.io/` is a separate mirror. It has unrelated website edits and staged path changes; never stage those as project work. Use an isolated Git worktree when preparing GitHub-only publication.
- Before project work, read the latest GitHub copy of `SIG_compiler_project/log.md`; local `log.md` is a stale snapshot. Only append to the remote log when explicitly asked, and include KST timestamp, summary, status, and evidence boundary.
- The unified specification is `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md`; obey M0 → M1 → M2 → M3 and later integration gates. Do not start PREEMPT_RT, AUTOSAR or SPE/FreeRTOS work before Core gates pass.
- `aisa-vla-orin` is active. Never stop, mutate or compete with that workload. No GPU query/kernel, sanitizer, Nsight or benchmark without a safe test window.
- CUDA Toolkit observed at `/usr/local/cuda-13.2`, NVCC 13.2.86. It is not on `PATH`; re-check its existence before a build and use the explicit path if needed.
- Build/test only inside the existing `rt-mlir-dev` container using `docs/container_workflow.md`. No host package/system changes, privileged mode, host networking, power/boot/device-tree/firmware changes or reboot without approval and rollback plan.

## 3. Current implementation

### CUDA kernels

- K0: vector addition.
- K1: naive FP32 GEMM correctness reference.
- K2: 16×16 shared-memory tiled GEMM with M/N/K tail handling.
- K3: naive full-K output-row sliced GEMM.
- Matched comparison baseline: 16×16 tiled GEMM over a validated output-row range.

The launch API uses `VectorAddView`/`GemmView` with declared element capacities and `RowRange`. Host validation checks null pointers, positive dimensions, declared extents and checked size products. A fixed `sm_87` Grid Y guard rejects launches beyond 65,535 16-row blocks. A shared partition helper rejects invalid slice counts and returns non-empty ranges. Capacity declarations do not verify actual allocation size, pointer provenance, device accessibility or aliasing; those remain caller obligations.

### Host-only runtime model

- `runtime/serial_dispatcher.*`: `SerialDispatcher` supports FIFO and fixed-priority request selection, one in-flight slice, monotonically ordered per-request slice ordinals, and matching completion-token validation.
- `runtime/logical_replay.*`: deterministic replay with unitless logical time and configurable positive slice costs. It models completion at the configured time, reuses the same input trace across policy variants, and marks `modeled_deadline_miss`.
- Tested host scenarios cover FIFO/fixed-priority same-time arrivals, HP arrival during an active slice, HP arrival exactly at a slice boundary, unsliced versus fixed-sliced dispatch, duplicate/stale completions, duplicate request IDs, invalid durations, deadlines/overflow and deterministic replay.
- The replay does **not** use CUDA, clocks, a CUDA event, the driver queue, or measured execution costs. Never interpret logical ticks as microseconds, hardware response time or GPU performance. This model is not an M1 hardware scheduling result.
- The future CUDA adapter must only call `complete(token)` after actual CUDA Event/stream completion. Launch API return is submission status, not operation completion.

### Build/test surface

`CMakeLists.txt` defines `rtmlir_kernels`, `rtmlir_host_contracts`, `rtmlir_cuda_correctness`, and a CUDA-independent C++17 `rtmlir_runtime`/`rtmlir_scheduler_tests` library/test. CTest currently includes the host contract and host scheduler tests. The top-level configure still identifies CUDA because the complete project includes CUDA kernels.

Reproduce safe checks in the running project container:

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

Last observed validation: CUDA 13.2.86 / `sm_87` CMake/Ninja build succeeded; CTest passed 2/2 (`host_contracts`, `scheduler_tests`); both host test binaries passed when run directly; correctness CLI help/default-invalid paths were checked without `--gpu`. These results prove host behavior and target compilation only.

## 4. Evidence ledger

### Confirmed by source/build/host tests

- CUDA translation units compile for `sm_87` in the project container.
- Declared buffer capacity, dimension/range, fixed Grid Y and row-partition boundaries are host-tested.
- M=17 partition counts 1/2/4/8/16 are covered exactly once per row by the host contract tests.
- Tiled row-sliced kernel is present and compiles; it has not passed on-device correctness yet.
- The logical scheduler obeys its tested state and event ordering under simulated completion.

### Still unknown / unverified

- Current live device runtime compatibility, actual device limits and stream-priority range.
- Numerical correctness of K0-K3 or tiled-sliced GEMM on the GPU.
- Device pointer/access and alias behavior beyond caller-declared contracts.
- Memcheck/racecheck/synccheck outcomes.
- CUDA Event timing, CPU submit/completion timing, Nsight start/completion timeline.
- Real HP response, LP throughput, utilization, launch overhead, deadline misses, or any performance benefit.
- M1 scheduler behavior on actual CUDA completion boundaries.
- Selected/pinned LLVM/MLIR/NVVM toolchain compatibility and any MLIR pass/codegen.
- Research novelty relative to existing work.

## 5. Current milestone interpretation

- **M0:** environment/feasibility artifacts exist. LLVM/MLIR/NVVM compatibility remains an open decision; do not imply it is proven.
- **M1:** CUDA kernel and host-validation foundation is implemented. Host-only scheduler semantics are tested. The M1 exit gate is not met because no safe GPU validation, sanitizer, measured timeline, or raw hardware experiment exists.
- **M2:** not started. Wait for M1/Core and a pinned compatibility decision. Required proof includes pass input/output IR, legality/negative tests, generated independent boundaries, GPU code/binary and numerical execution.
- **M3+:** cost-aware runtime follows M2. PREEMPT_RT Linux, AUTOSAR Adaptive, and SPE FreeRTOS are important final integration targets after Core gates, subject to compatibility, licensing, approval, and recovery requirements.
- A final success story should connect at least one defined problem to a reproducible intervention/result in the GPU/compiler/runtime path and in the selected RTOS/AUTOSAR/SPE integration paths. Merely compiling or wiring APIs is not sufficient; see the problem-solving record and acceptance procedure in `docs/problem_discovery_and_improvement.md`.

## 6. Recommended next decisions/actions

1. Do not run GPU work while `aisa-vla-orin` is active. Arrange/obtain a safe non-conflicting window first.
2. At that window: read-only device query, record device/driver/runtime and actual Grid/priority limits; then run K0 and small GEMM correctness before larger tests.
3. Run correctness for all kernels and matched baselines, including tails and slice counts, then Compute Sanitizer.
4. Integrate CUDA completion with `SerialDispatcher`; use one in-flight slice and check the queue only after actual completion. Do not conflate submit return with completion.
5. Implement CPU monotonic and CUDA Event measurements with clock domains kept separate. Store fixed request traces and raw artifacts.
6. Compare B0 FIFO unsliced, B1 real CUDA priority stream, B2 fixed-priority host dispatch unsliced, and B3 fixed-priority fixed-sliced under the same input trace. Include losses/negative cases and uncertainty.
7. Only after Core/M1 gates pass, finalize a pinned LLVM/MLIR/NVVM compatibility plan and start M2.

## 7. Source reading map

Start from `README.md` → `AGENTS.md` → unified specification → latest remote `log.md` → `docs/problem_discovery_and_improvement.md` → `docs/M1_plan.md` → `reports/m1_kernel_implementation.md` → `reports/next_actions_after_review.md`. Inspect the actual source before changing behavior. The README is an index; the unified spec is the authority when the summaries differ.

When reporting progress, use separate labels for **host compile**, **host tests**, **logical model**, and **GPU measurements**. A pass in one category is not evidence for another.
