# M1 Implementation Plan: CUDA Kernel and Scheduling Reproduction

The bounded M1 hand-written CUDA/scheduling reproduction gate is complete for the encoded fixtures and profiled trace scenario. On 2026-12-07, expanded correctness fixtures passed all four Compute Sanitizer modes. The four-baseline scheduler matrix has a five-repetition historical pilot and a pre-registered 20-repetition follow-up (320 measured rows) over two LP shapes and two HP release offsets. A host event trace and one Nsight Systems 2026.3.1 timeline show HP dispatch after an LP slice completion. Results remain workload-dependent; slicing has a large stream-span cost. AISA service impact and broader generalization were not measured; M2 has not started.

## Scope

Stay with FP32 row-major matrices and independent output-row slices. A slice computes the complete K reduction for a disjoint row interval; do not split K or add partial-sum merging. M1 proves the scheduling-boundary behavior with hand-written CUDA only; it does not count as the MLIR compiler contribution.

## Current files

- `CMakeLists.txt` — C++/CUDA targets with `sm_87` as the default architecture; CTest registers host-only checks.
- `kernels/include/rtmlir/kernels.cuh`, `kernels/reference/contracts.cpp` — typed views and host-side validation.
- `kernels/reference/vector_add.cu` — K0 launch/runtime smoke kernel.
- `kernels/reference/gemm_naive.cu` — K1 correctness reference.
- `kernels/reference/gemm_tiled.cu` — K2 shared-memory tiled baseline.
- `kernels/reference/gemm_rows_sliced.cu` — K3 naive output-row ranges with full K reduction.
- `kernels/reference/gemm_rows_tiled.cu` — K2-matched tiled row-sliced baseline.
- `kernels/tests/host_contracts.cpp` — GPU-free input boundary checks.
- `kernels/tests/cuda_correctness.cpp` — deterministic CPU-reference comparison, opt-in only via `--gpu`.
- `runtime/serial_dispatcher.cpp` — CUDA-independent FIFO/fixed-priority one-in-flight request dispatcher.
- `runtime/cuda_completion.cpp` — CUDA event query adapter; only successful event completion advances the dispatcher, while asynchronous errors fail the in-flight request.
- `runtime/logical_replay.cpp` — deterministic unitless-time replay for unsliced and fixed-slice policy semantics.
- `runtime/tests/scheduler_gpu_experiment.cpp`, `scheduler_gpu_trial.cpp`, `priority_stream_trial.cpp` — opt-in four-baseline HP/LP trace runner, including independent CUDA priority streams and a validated `--repetitions N` control.
- `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv` — latest clean 320-row exploratory timing data across four baselines, two LP shapes, two release offsets, and 20 repetitions per cell. The exact console transcript is in the companion `.log`; the 80-row and 12-row runs remain historical evidence.
- `reports/m1_scheduler_followup_analysis.py` — reproduces matrix validation, cell summaries, and the predeclared paired bootstrap interval.

K0–K3 compile for `sm_87`; CMake/Ninja build and all three host CTests pass. Expanded encoded GPU cases passed all four Compute Sanitizer modes. The 320-trial scheduler follow-up passed output checks but was not run under Sanitizer. Results are exploratory and Nsight evidence remains open. See the dated GPU and scheduler reports.

On 2026-12-07, GPU correctness coverage was expanded to nine K1/K2 shapes including M/N/K tile edges, a mid-sized shape, and applicable K3/tiled-sliced counts up to `S=M`; all four Compute Sanitizer tools reported zero errors. See `reports/m1_gpu_boundary_matrix_2026-12-07.md`.

## Planned API/function units

- K0: `launch_vector_add(VectorAddView, stream)` plus range checks.
- K1: `launch_gemm_naive(GemmView, stream)` as the simple correctness reference.
- K2: `launch_gemm_tiled(GemmView, stream)` with edge handling for non-tile-aligned dimensions.
- K3: `launch_gemm_rows(GemmView, RowRange, stream)`; each launch computes full K for its disjoint output rows.
- Validation: deterministic input generation, double-accumulated CPU reference, declared buffer capacities, Grid Y checks, and max absolute/normalized error reporting. The current K-scaled FP32 tolerance is provisional pending real GPU runs.
- Scheduler probe: host policy semantics and a separate CUDA runner exist. The runner polls completion events, observes HP readiness, and redispatches only at completion boundaries. Its timestamps are host-observed and its trial count is insufficient for performance claims.
- The completion correctness harness synchronizes before its event query. Separately, the scheduler experiment exercised non-blocking event polling on the live GPU and passed LP/HP output comparisons.
- `runtime/tests/scheduler_gpu_experiment.cpp --gpu` runs FIFO unsliced, host fixed-priority unsliced, CUDA-priority unsliced, and fixed-priority 16-slice trials with the same GEMM pair and release delay. The first, second, and fourth use a one-in-flight dispatcher; CUDA priority uses distinct low/high-priority streams. It is opt-in and excluded from CTest. Timing is preliminary and not a benchmark result.

## Host-only scheduling model

`runtime/` contains a CUDA-independent `SerialDispatcher` and deterministic logical-time replay harness. It exercises FIFO unsliced, fixed-priority unsliced, and fixed-priority fixed-slice policies over the exact same immutable arrival trace. A modeled slice completion is an input to the dispatcher; it is not a CUDA event or measured duration.

The model enforces one in-flight slice, advances a request cursor only after matching completion, processes completions and same-time arrivals before the next dispatch, and records modeled deadline outcomes. It validates policy/event semantics only. It does not validate GPU execution, stream priority, launch/completion costs, actual response time, throughput, or deadlines on hardware. The CUDA adapter must call `complete(token)` only after observing real CUDA completion.

## Correctness matrix

> **2026-12-07 expanded run:** The current harness covers nine K1/K2 shapes, including `(128,64,128)`, and 51 applicable row-slice `(shape, S)` combinations per sliced kernel. The historical matrix bullets below are superseded by `reports/m1_gpu_boundary_matrix_2026-12-07.md`.

- Historical initial GPU run: eight cases. The later expanded run supersedes it with nine shapes, including minimum `(1,1,1)`, exact tile `(16,16,16)`, one-past tile `(17,17,17)`, K tails `(18,15,31)` and `(18,17,33)`, mid-sized `(128,64,128)`, and prior irregular shapes. K1/K2 passed all; see `reports/m1_gpu_boundary_matrix_2026-12-07.md`.
- K3 and tiled-row slice counts drawn from 1/2/4/8/16/17/18/37 were run where `S<=M`, including `S=M` on tested dimensions; host partition invariants separately cover every `1 <= S <= M <= 257`.
- Invariants: union of output row intervals equals `[0,M)`, pairwise intersections are empty, K reduction is complete, no writes outside C.
- Compare unsliced reference to each variant with documented dtype/shape-specific absolute and relative tolerance; report max errors.
- Invalid ranges (`row_begin < 0`, `row_end > M`, empty/reversed) must be rejected at host boundary.
- Use Compute Sanitizer only after runtime access is confirmed and within the agreed test window.

## Runtime experiment progression

1. S0 isolated: measure unsliced and sliced low-priority GEMM separately.
2. Compare FIFO unsliced and CUDA stream-priority unsliced.
3. Reproduce low-priority long job followed by high-priority short job; timestamp ready, submit, and completion with one CPU monotonic clock domain and CUDA event GPU time separately.
4. Completed exploratory version: a single-dispatcher serialized runner submits one LP tile/slice, polls CUDA completion, then re-evaluates the ready queue. It currently uses a fixed-priority policy and default stream.
5. Compare fixed slice sizes and record HP response / miss count together with LP throughput, launch overhead, GPU utilization, and observed blocking proxy.
6. Only later, measure controlled in-flight depth 1/2/4; never treat stream priority as preemption.

Use a fixed seed and identical arrival schedule across baselines. Profile traces are separate from primary timing runs when tracing overhead may affect results. Do not set clock, power mode, fan, affinity, or real-time scheduler settings as part of M1.

## M1 exit gate

- [x] User-authorized safe GPU window; live process inspection showed `aisa-vla-orin` running only `sleep infinity`, with no active inference/simulation workload. This is not an AISA service-impact measurement.
- [x] Runtime query records actual device name, compute capability, SM count, Grid limits, and stream-priority range.
- [x] K0–K3 compile for `sm_87` inside the project container.
- [x] Execute the encoded K0–K3 numerical/slice correctness cases; Compute Sanitizer memcheck/racecheck/synccheck/initcheck report zero errors.
- [x] Application trace and one Nsight 2026.3.1 GPU timeline show the HP kernel between LP slices after a host-observed CUDA completion boundary; no preemption claim.
- [x] Raw reports include environment, published source commit references, source/binary hashes, deterministic input formula (no RNG seed), power mode, and run parameters; exact driver release remains unknown.
- [x] Initial negative/variable HP outcomes and LP stream-span costs are retained; sample count is exploratory only.

> **Trace boundary:** `reports/m1_completion_boundary_trace_2026-12-07.md` records a host `steady_clock` event trace and an Nsight Systems 2026.3.1 GPU timeline for one fixed-sliced scenario. This satisfies the bounded launch-boundary reproduction gate, not generalization, AISA impact, WCET, or in-flight preemption.
