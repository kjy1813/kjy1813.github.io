# M1 Implementation Plan: CUDA Kernel and Scheduling Reproduction

The M1 CUDA kernel baseline and host-only logical scheduler model are implemented. GPU correctness and hardware scheduling tests have not been run. Any GPU execution still requires a non-conflicting test window because `aisa-vla-orin` is active.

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
- `runtime/logical_replay.cpp` — deterministic unitless-time replay for unsliced and fixed-slice policy semantics.
- `workloads/traces/sample_arrivals.json`, `experiments/` — fixed seeded arrival schedules and raw measurements.

K0–K3 compile for `sm_87`; CMake/Ninja build and both host-only CTests pass. CUDA execution and numerical correctness remain unverified until a safe GPU window is available.

## Planned API/function units

- K0: `launch_vector_add(VectorAddView, stream)` plus range checks.
- K1: `launch_gemm_naive(GemmView, stream)` as the simple correctness reference.
- K2: `launch_gemm_tiled(GemmView, stream)` with edge handling for non-tile-aligned dimensions.
- K3: `launch_gemm_rows(GemmView, RowRange, stream)`; each launch computes full K for its disjoint output rows.
- Validation: deterministic input generation, double-accumulated CPU reference, declared buffer capacities, Grid Y checks, and max absolute/normalized error reporting. The current K-scaled FP32 tolerance is provisional pending real GPU runs.
- Scheduler probe: host policy semantics exist; actual CUDA arrival/submit/completion timestamps and event-driven dispatch remain pending.

## Host-only scheduling model

`runtime/` contains a CUDA-independent `SerialDispatcher` and deterministic logical-time replay harness. It exercises FIFO unsliced, fixed-priority unsliced, and fixed-priority fixed-slice policies over the exact same immutable arrival trace. A modeled slice completion is an input to the dispatcher; it is not a CUDA event or measured duration.

The model enforces one in-flight slice, advances a request cursor only after matching completion, processes completions and same-time arrivals before the next dispatch, and records modeled deadline outcomes. It validates policy/event semantics only. It does not validate GPU execution, stream priority, launch/completion costs, actual response time, throughput, or deadlines on hardware. The CUDA adapter must call `complete(token)` only after observing real CUDA completion.

## Correctness matrix

- Encoded shapes: `(37,29,23)`, `(17,13,7)`, and `(5,7,3)`; GPU cases remain unexecuted.
- Slice counts: 1, 2, 4, 8, 16 on M=17, including tail and one-row slices.
- Invariants: union of output row intervals equals `[0,M)`, pairwise intersections are empty, K reduction is complete, no writes outside C.
- Compare unsliced reference to each variant with documented dtype/shape-specific absolute and relative tolerance; report max errors.
- Invalid ranges (`row_begin < 0`, `row_end > M`, empty/reversed) must be rejected at host boundary.
- Use Compute Sanitizer only after runtime access is confirmed and within the agreed test window.

## Runtime experiment progression

1. S0 isolated: measure unsliced and sliced low-priority GEMM separately.
2. Compare FIFO unsliced and CUDA stream-priority unsliced.
3. Reproduce low-priority long job followed by high-priority short job; timestamp ready, submit, and completion with one CPU monotonic clock domain and CUDA event GPU time separately.
4. Add a single-dispatcher serialized mode: submit one LP slice, wait/query completion without blocking the scheduler loop, then re-evaluate the ready queue.
5. Compare fixed slice sizes and record HP response / miss count together with LP throughput, launch overhead, GPU utilization, and observed blocking proxy.
6. Only later, measure controlled in-flight depth 1/2/4; never treat stream priority as preemption.

Use a fixed seed and identical arrival schedule across baselines. Profile traces are separate from primary timing runs when tracing overhead may affect results. Do not set clock, power mode, fan, affinity, or real-time scheduler settings as part of M1.

## M1 exit gate

- [ ] Safe test window and existing-workload non-interference confirmed.
- [ ] Runtime query records actual device name, compute capability, SM count, and stream-priority range.
- [x] K0–K3 compile for `sm_87` inside the project container.
- [ ] Execute K0–K3 and pass numerical/slice correctness cases in a safe GPU window.
- [ ] GPU trace proves launch boundaries and high-priority choice timing; no preemption claim.
- [ ] Raw outputs include environment snapshot, Git SHA once Git exists, binary hash, seed, power mode, and run parameters.
- [ ] Negative performance cases and launch/throughput costs are retained.
