# Advanced Algorithm and Kernel Research Plan

**Status:** Research proposal; no algorithm in this document is claimed as implemented or novel.  
**Plan revision:** 2026-12-06 KST  
**Parent project:** RT-MLIR — Jetson AGX Orin GPU compiler and deadline-aware runtime  
**Implementation order:** Preserve the existing Core gates (M1 GPU correctness → M2 MLIR pass/codegen → M3 runtime). The RTOS, AUTOSAR and SPE tracks remain M4–M6.

## 1. Research principle: design, do not merely integrate

The goal is to turn each integration track into a measurable systems-research contribution. For every proposed algorithm or kernel:

1. Reproduce a concrete failure or performance limitation in a named workload.
2. Define the metric, clock domain, baseline and failure condition before changing code.
3. Inspect the relevant source path and distinguish competing root-cause hypotheses.
4. Implement one bounded intervention with explicit invariants and a rollback path.
5. Compare against strong, fair baselines using the same workload and environment.
6. Preserve raw traces, correctness tests, negative results and uncertainty.

A new name or a larger codebase is not evidence of novelty. The contribution is established only if the design is technically distinct from prior work, solves a measured problem, and survives correctness and non-regression tests.

## 2. Proposed original GPU kernel and scheduling work

### 2.1 K4 — 2D Tile-Range Sliced GEMM

**Problem in the current kernel family:** K3 and the matched tiled-sliced reference divide output work by row ranges. Row slicing is simple and legal, but its scheduling granularity is tied to the M dimension. For narrow-M, wide-N, irregular or poorly divisible shapes, row ranges may provide too few independent slices or uneven work.

**Design:** implement a tiled GEMM in which a launch owns a contiguous range of flattened 2D output tiles. For a 16×16 output tile:

- tiles_m = ceil(M / 16), tiles_n = ceil(N / 16).
- total_tiles = tiles_m × tiles_n.
- A slice is [tile_begin, tile_begin + tile_count).
- CTA blockIdx.x handles tile_id = tile_begin + blockIdx.x.
- Map tile_m = tile_id / tiles_n, tile_n = tile_id % tiles_n.
- Each CTA computes the complete K reduction for its output tile, using shared-memory A/B tiles and explicit M/N/K tail handling.
- Every output tile belongs to exactly one slice. K is not split and no cross-slice partial-sum reduction is required.

**Fit with the current API:** preserve the existing GemmView (shape and declared capacities) and RowRange API as the baseline. Add a TileRange with a half-open [begin, end) interval over flattened output-tile IDs, plus checked tile-count calculation, tile-range validation/partition helpers, and a launch_gemm_tiles_tiled(view, tile_range, stream) entry point. Validate multiplication overflow, non-empty ranges, end <= total_tiles, and the actual device grid.x limit. Do not silently replace the existing row-sliced kernel; both implementations are needed for an ablation. The current header is in kernels/include/rtmlir/kernels.cuh and host contracts are in kernels/reference/contracts.cpp.

This creates more flexible independent launch boundaries than row-only slicing while preserving disjoint output ownership.

**Required invariants and tests:**

- Tile ranges cover [0, total_tiles) exactly once: no gaps, overlaps or empty slices.
- Every tile performs the full K reduction.
- M/N/K tails, non-square matrices, narrow M, narrow N and irregular dimensions are covered.
- Slice counts include 1, a non-divisor of total_tiles, total_tiles, and invalid values.
- Compare numerically against CPU reference, K2 tiled GEMM and cuBLAS/cuBLASLt where supported.
- Run Compute Sanitizer only after basic GPU correctness and only in an approved GPU window.

**Primary hypothesis:** 2D tile slicing exposes useful scheduling boundaries for shapes where row slicing is too coarse or imbalanced. It may also increase launch overhead or reduce locality; those are expected trade-offs to measure, not hide.

### 2.2 Optional K5 — fused tile epilogue

Only add K5 if the chosen inference workload demonstrably performs a separate bias, activation or simple elementwise epilogue after GEMM. Fuse the operation into the output-tile kernel and compare:

- one fused launch versus separate GEMM + epilogue launches;
- memory traffic and end-to-end latency;
- per-slice execution duration and high-priority blocking;
- numerical equivalence and tail behavior.

Fusion can improve throughput but make a non-preemptive slice longer. Retain both fused and unfused variants if the latency/throughput trade-off is workload-dependent. Do not implement speculative fusion without a measured target operation.

### 2.3 DATS — Deadline-Aware Tile Scheduler

**Research question:** Can a runtime choose the amount of 2D output-tile work per launch so that it reduces high-priority waiting at slice boundaries without destroying low-priority throughput?

DATS is a proposed soft-real-time policy over independently executable K4 slices. It does not preempt an in-flight CUDA kernel.

**Inputs per request:** release time, absolute deadline, priority class, GEMM shape, kernel variant, remaining tile count, and current runtime state.

**Online cost model:**

\[
\widehat T_{slice}(n, s) = \widehat L_s + n\,\widehat C_{tile}(s, M,N,K)
\]

where n is tile count, s is the kernel variant, L is launch/dispatch overhead and C_tile is the measured per-tile cost for the shape/variant. Maintain estimates from completed CUDA events, with a conservative empirical upper quantile or confidence margin. Keep CPU timestamps and CUDA-event durations in separate clock domains.

**Dispatch procedure:**

1. Admit or reject/degrade a request using predicted remaining work and its deadline slack.
2. Select the next ready request using priority class, then least predicted laxity within a class.
3. Compute a maximum permitted non-preemptive slice budget from the configured high-priority blocking objective.
4. Convert that budget to a tile count using the cost model; clamp to validated minimum/maximum tile counts.
5. Launch one slice. Do not dispatch the next slice or mark completion until the matching CUDA event reports actual completion.
6. At the completion boundary, re-evaluate the ready queue and select again.
7. Update the cost model from the observed completion duration and record prediction error.

A useful initial tile-count rule is:

\[
n = \operatorname{clip}\left(
\left\lfloor\frac{B_{slice}-\widehat L_s-G}{\widehat C_{tile}}\right\rfloor,
n_{min},n_{max}\right)
\]

where B_slice is the configured slice-time budget and G is a guard margin derived from baseline measurements. If the predicted minimum legal slice already exceeds B_slice, mark the blocking budget infeasible and invoke an explicit admission/degradation policy or dispatch the minimum slice with an over-budget flag; do not claim the blocking objective was met. If the cost estimate is unavailable or unstable, fall back to a conservative fixed slice.

**Important limitation:** empirical P95/P99 or an upper confidence estimate is not WCET. DATS is a measured soft-real-time scheduling proposal, not a hard-real-time guarantee.

**Baselines:** FIFO unsliced; fixed-priority unsliced; fixed-size row slicing; fixed-size 2D tile slicing; EDF/least-laxity selection with fixed slices; DATS with adaptive tile count.

**Metrics:** high-priority response P50/P95/P99/P99.9, deadline-miss ratio, low-priority throughput, slice launch overhead, GPU utilization, cost-model prediction error, and per-shape numerical correctness.

## 3. RTOS / PREEMPT_RT research

### 3.1 SA-LLF — Submission-Aware Least-Laxity-First CPU Dispatcher

**Problem:** a GPU request can miss its response objective before GPU execution begins because the CPU-side runtime thread wakes late, waits on a lock/queue, or submits work late.

**Design:** build a bounded C++ user-space dispatcher that ranks CPU-side submission jobs using predicted end-to-end laxity:

\[
L_i = D_i - t_{now} - \widehat C_{cpu-submit,i}
      - \widehat C_{gpu-rem,i} - \widehat C_{delivery,i}
\]

Select the smallest non-negative laxity first, with explicit priority-class and aging rules to prevent starvation. CPU submission cost, GPU remaining-work estimate and result-delivery cost must be tracked separately. A dispatcher must not block on GPU completion while holding a scheduling lock.

The policy runs above Linux scheduling. Use POSIX thread policies and CPU affinity as controlled mechanisms; do not claim that this is a replacement Linux kernel scheduler.

**Priority-inversion work:**

- Reproduce Low/Medium/High priority inversion with a bounded synthetic workload.
- Compare ordinary mutexes with PTHREAD_PRIO_INHERIT.
- Instrument per-lock wait time, hold time, owner, waiter priority and critical-section budget overruns.
- Add a lock-budget monitor and refactor long critical sections or use bounded handoff queues where evidence supports it.
- Keep CUDA calls, blocking I/O and waits outside shared critical sections.

**Baselines:** FIFO dispatcher; fixed-priority dispatcher; EDF/LLF dispatcher; SA-LLF; each with and without PI mutexes where valid. Compare ordinary Linux and PREEMPT_RT only under matched hardware, power, affinity, workload and tracing conditions.

**Metrics:** wake-up latency, dispatch delay, mutex blocking, lock hold-time distribution, CPU submission delay, GPU enqueue time, end-to-end response, jitter, CPU utilization and deadline misses.

**Safety:** first validate with CPU-only tests and bounded synthetic load. No kernel replacement, global scheduler changes, unbounded SCHED_FIFO loop or PREEMPT_RT installation without explicit approval, compatibility evidence, maintenance window and rollback plan.

### 3.2 Optional kernel-level research gate

Do not patch the Jetson production Linux scheduler as an early milestone. First prove that a user-space scheduling policy exposes a repeatable limitation. If a kernel-level contribution is still justified, prototype it in an isolated VM/QEMU or a separate development kernel, define a narrow scheduler hook, and compare against upstream Linux/PREEMPT_RT. Deployment to the shared AGX Orin is a separate approval decision.

## 4. AUTOSAR Adaptive research

### 4.1 QAPS — Queue-Aware Progress Supervision

**Problem:** process liveness does not prove inference progress. A service can continue sending heartbeats while requests are stuck, and a busy but progressing GPU queue can cause false alarms if every request uses one fixed timeout.

**Design:** implement a project-level supervisor that combines service liveness, stage progress, queue state and request deadlines. Map its functions to actual AUTOSAR APIs only when the selected CAPI/runtime provides them. Otherwise label it a PHM-inspired prototype.

Track ordered request stages:

ACCEPTED → QUEUED → DISPATCHED → GPU_SUBMITTED → GPU_COMPLETED → PUBLISHED

Maintain request ID, session ID, monotonic sequence, stage-entry time, queue depth, oldest queued age, last completed sequence and service heartbeat.

**Classification policy:**

- HEALTHY: service is alive and stage progress is within its calibrated envelope.
- CONGESTED: queue age/depth is high but completion sequence continues to advance.
- STALLED: a stage has exceeded its progress budget and the relevant progress counter has stopped advancing.
- FAILED: process exit, unrecoverable runtime error, or repeated confirmed supervision failure.
- RECOVERING: authorized restart/reconnect is in progress.

Use stage-specific limits calibrated from the same workload and load condition, hysteresis/consecutive evidence to control false alarms, and a hard application deadline that is never silently extended. Queue congestion may justify backpressure or a degraded service mode; it must not be mislabeled as a process crash. A missed request deadline remains a request-level failure even if the service is alive.

**Actions:** reject or defer low-priority work under overload; publish a degraded status; notify the client; request an authorized service restart only after confirmed failure; use session IDs to reject stale results after restart.

**Baselines:** Alive-only monitoring; fixed per-request timeout; static stage timeout; QAPS. Test service crash, delayed GPU completion, queue saturation, missing checkpoint, out-of-order stage event, stale result after restart and healthy-but-slow overload.

**Metrics:** detection latency, false-positive/false-negative rate, deadline-miss detection, time-to-classification, recovery time, restart count, CPU/memory overhead and end-to-end latency overhead.

### 4.2 AUTOSAR implementation boundary

First verify the exact AUTOSAR CAPI tag, supported APIs, license terms, ARM64 build and runtime compatibility. Separate actual ara::com, ara::exec, State Management and PHM APIs from project-owned C++ code. If CAPI is not usable, use vsomeip/IPC as a clearly labeled SOME/IP or Adaptive-architecture-inspired prototype; do not claim a complete Adaptive Platform implementation. A systemd supervisor is not ara::exec.

## 5. SPE Cortex-R5 / FreeRTOS research

### 5.1 SHMP — Session-aware Health Monitoring Protocol

**Problem:** a simple periodic heartbeat cannot reliably distinguish a current healthy runtime from delayed, duplicated, reordered or stale messages from a previous runtime session.

**Protocol fields:** protocol version, message kind, payload length, boot/session ID, monotonically increasing sequence number, runtime state, health flags and CRC/checksum. Validate length/version/session/sequence/checksum before updating monitor state.

**FreeRTOS tasks:** bounded RxTask, periodic DeadlineMonitorTask, FaultStateTask, TxTask, and optional diagnostic task. Prefer static task/queue allocation where supported. Define queue-full behavior, timer wraparound behavior, duplicate/reordered packet handling and session restart semantics.

**State machine:** INIT → HEALTHY → SUSPECT → FAILED → RECOVERING → HEALTHY. A missed heartbeat can move to SUSPECT; a valid matching-session heartbeat can restore HEALTHY; repeated misses or invalid progress can move to FAILED. Recovery notification is idempotent and requests application-level recovery; it does not reset or preempt GPU work.

**Baselines:** basic heartbeat; heartbeat + sequence number; full session-aware protocol with CRC, bounded queue and explicit recovery state machine.

**Metrics:** IVC RTT, loss/duplicate/reorder detection, detection latency, false alarms, task jitter, queue high-water mark, stack watermark, static memory footprint and recovery-notification latency. Do not subtract Linux and R5 timestamps unless their clock domains are measured and synchronized; RTT is the initial safe metric.

### 5.2 Hardware feasibility gate

Before any firmware or Device Tree work, verify the exact L4T release, board/module SKU, SPE SDK, FreeRTOS port, IVC driver/channel support and recovery procedure. Start with a host-side protocol emulator and fault-injection tests. Actual SPE flashing, Device Tree changes or IVC activation require explicit approval and a tested recovery path.

## 6. Cross-layer experiment design

Use one fixed request trace and add one system layer at a time:

| Group | GPU/runtime | CPU OS | Service supervision | SPE |
|---|---|---|---|---|
| G0 | unsliced baseline | ordinary Linux | in-process | none |
| G1 | fixed row/tile slices | ordinary Linux | in-process | none |
| G2 | DATS | ordinary Linux | in-process | none |
| R1 | same GPU binary/policy | ordinary Linux + SA-LLF/PI | in-process | none |
| R2 | same GPU binary/policy | PREEMPT_RT + same CPU policy | in-process | none |
| A1 | same execution path | matched CPU configuration | Alive-only | none |
| A2 | same execution path | matched CPU configuration | QAPS / actual PHM mapping | none |
| S1 | same execution path | matched CPU configuration | same as A2 | emulator |
| S2 | same execution path | matched CPU configuration | same as A2 | real SPE, only if approved and supported |

Do not compare groups if the workload, model, precision, arrival trace, power mode, background load or measurement clock changed without documenting the confounder. Keep CPU scheduling delay, CUDA submission, GPU execution, service/IPC and R5 notification as separate intervals.

## 7. Implementation gates and deliverables

| Gate | Work | Exit evidence |
|---|---|---|
| Core M1 | Run K0–K3 and current tiled-sliced baseline safely | GPU numerical correctness, sanitizer, device limits and raw traces |
| Core M2 | Implement K4 and MLIR legality/codegen path | IR before/after, tile-range legality tests, generated binary and GPU correctness |
| Core M3 | Implement DATS and real CUDA completion adapter | fixed-trace A/B results, launch-boundary trace, cost-model error and throughput trade-off |
| M4 | SA-LLF, PI/lock monitor, PREEMPT_RT A/B | reproducible inversion/jitter baseline, before/after metrics, approved RT-kernel evidence if used |
| M5 | QAPS and AUTOSAR service lifecycle integration | fault-injection matrix, false-alarm/detection/recovery data, exact API/conformance boundary |
| M6 | SHMP emulator then SPE/FreeRTOS if feasible | protocol tests, fault-injection results, actual firmware/IVC evidence if available |
| M7 | Cross-layer integration | end-to-end trace showing delay/fault origin, intervention, before/after and remaining limitations |

Each gate requires source code, unit/integration tests, reproducible commands, raw data, environment snapshot, and a report distinguishing implemented, host-tested, GPU-tested, emulated and hardware-validated behavior.

## 8. Research quality and stop conditions

- Do not claim novelty until a related-work search compares the algorithm and kernel against published GPU scheduling, tiled GEMM, real-time scheduling, PHM and watchdog designs.
- Do not claim WCET, hard real-time, ISO 26262, ASIL or AUTOSAR certification from percentile measurements or a prototype.
- Do not call a user-space dispatcher a Linux kernel scheduler.
- Do not call vsomeip alone an AUTOSAR Adaptive Platform.
- Do not call the SPE monitor a GPU controller.
- Do not add K5, kernel patches, adaptive thresholds or recovery actions unless a baseline reveals a specific need.
- If an intervention worsens throughput, jitter, false alarms or recovery stability, preserve the result and revise the design rather than tuning only for a favorable metric.

**Recommended primary research contributions:** K4 2D tile-range sliced GEMM + DATS.  
**Recommended system contribution:** SA-LLF with measured priority-inversion and CPU-to-GPU submission analysis.  
**Recommended AUTOSAR contribution:** QAPS with congestion-versus-stall classification.  
**Recommended embedded contribution:** SHMP with sequence/session-aware fault detection.

These are proposed contributions. Their novelty, feasibility and benefit remain to be established experimentally.
