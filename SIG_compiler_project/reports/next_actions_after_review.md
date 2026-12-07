# Next Actions After Independent M1 Review

> **Historical plan notice (2026-12-07):** This document records the pre-GPU-test review state. Later bounded correctness, sanitizer, completion-event, and HP/LP experiment evidence is in the dated reports linked from `README.md` and `docs/dossier/`. Keep this review for its original findings; do not treat old “not implemented/not run” wording as current status without checking those later records.

**Prepared:** 2026-12-04 KST  
**Source:** latest remote review entry in GitHub `SIG_compiler_project/log.md` (commit `e72c1b6`, 2026-12-03 13:53 KST), checked against current code and `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md`.  
**Safety:** Do not stop or alter `aisa-vla-orin`. No GPU launch, device query, sanitizer, profiler, or benchmark until a safe non-conflicting test window is confirmed. Do not update `log.md` unless the user asks.

## Current evidence boundary

- K0 vector add, K1 naive GEMM, K2 tiled GEMM, K3 naive full-K output-row slicing, and the matched tiled row-sliced baseline are implemented.
- GEMM launchers enforce the fixed `sm_87` Grid Y bound; input views declare element capacities; a shared host partition helper checks and generates non-empty row slices.
- CMake/Ninja compilation for `sm_87` succeeds; host-only CTest passes 2/2, including capacity, grid-boundary, large-operation partition, exact row coverage, and logical dispatcher/replay scenarios.
- GPU correctness CLI help and invalid-argument behavior were exercised without launching kernels. The host contract executable was also run directly.
- On 2026-12-07, the user approved a short correctness window: `rtmlir_cuda_correctness --gpu` returned success for its encoded K0–K3 and tiled-row-sliced small fixtures. See `reports/m1_gpu_correctness_2026-12-07.md` for exact shapes and error values. This does not establish correctness for all inputs, sanitizer safety, device properties, actual scheduling, performance, or non-interference with AISA.
- A CUDA-independent serial dispatcher and logical-time replay harness now exist for host policy testing. No CUDA completion adapter or M2 MLIR pass exists. The host model is not GPU scheduling evidence; do not describe M1 as complete.

## Review findings checked against source

| Finding | Source evidence | Classification |
|---|---|---|
| GEMM Grid Y is formed as `ceil(rows/16)` with no upper-bound guard | `kernels/reference/contracts.cpp`, all GEMM launchers | Addressed for the fixed `sm_87` baseline; Grid Y boundary is host-tested. Live device property remains unqueried. |
| GEMM views do not declare allocation extents | `kernels/include/rtmlir/kernels.cuh`, `kernels/reference/contracts.cpp` | Declared element capacities and checked products are enforced. Actual pointer provenance, device accessibility, and overlap remain caller obligations and cannot be proven by declared sizes. |
| The valid host-contract fixture uses scalar addresses for a large logical GEMM | `kernels/tests/host_contracts.cpp` | Replaced by backing arrays with matching extents. |
| K2 tiled and K3 naive-sliced are not a matched performance pair | `kernels/reference/gemm_rows_tiled.cu` | Matched tiled row-sliced baseline added; the encoded small GPU correctness cases passed on 2026-12-07, but performance remains unmeasured. |
| Current CUDA test serially queues slices on the default stream | `kernels/tests/cuda_correctness.cpp:125–138` | Correctness harness only; it does not implement or prove HP scheduling at slice boundaries. |
| The reported relative-error value has a denominator floor | `kernels/tests/test_support.hpp` | Renamed to `max_normalized_error`; max absolute error remains separately reported. Tolerance is provisional and unvalidated on GPU. |

## Ordered implementation plan

### P0 — Fix host-verifiable safety gaps first

#### 1. Guard per-launch Grid Y bounds

- **Files:** `kernels/include/rtmlir/kernels.cuh`, `kernels/reference/contracts.cpp`, `kernels/reference/gemm_naive.cu`, `kernels/reference/gemm_tiled.cu`, `kernels/reference/gemm_rows_sliced.cu`, `kernels/tests/host_contracts.cpp`.
- **Why:** with a 16-row tile, 65,535 y-blocks cover 1,048,560 rows; M=1,048,561 requires 65,536 y-blocks. The launch violates the documented CC 8.7 grid limit.
- **Change:** add a host-only `validate_grid_y_rows(row_count)`. For this fixed `sm_87` baseline, return `cudaErrorInvalidConfiguration` when `ceil(row_count/16) > 65,535`. Check full M for K1/K2, but only `row_end-row_begin` for K3, so a larger operation can still be split into valid row ranges. If other architectures become supported, source the limit from a runtime `cudaDeviceProp` query rather than reusing this constant.
- **Status:** implemented and host-tested. The oversized operation partitions into launch-valid local row counts. No CUDA API/device query is needed for these unit tests.

#### 2. Add declared buffer capacities to input views

- **Files:** `kernels/include/rtmlir/kernels.cuh`, `kernels/reference/contracts.cpp`, `kernels/tests/host_contracts.cpp`, `kernels/tests/cuda_correctness.cpp`.
- **Why:** pointer non-nullness and positive M/N/K do not establish that allocations can hold the requested tensors.
- **Change:** add element counts to `VectorAddView` and `GemmView`; use overflow-checked size calculations for `count`, M×K, K×N, and M×N. Require capacities at least those counts before launch. State explicitly that the caller must pass device-accessible, non-overlapping buffers; a declared capacity alone cannot prove the allocation behind an arbitrary pointer.
- **Status:** implemented and host-tested for valid capacities, each undersized buffer, null pointers, and zero/negative dimensions. Product calculations are overflow-checked; with positive `int` dimensions they cannot overflow `size_t` on the current 64-bit target, so the overflow branch is not directly reachable by this API's dimensions. Correctness fixtures use backing arrays matching their declared extents.

#### 3. Test row partition coverage as a pure host operation

- **Files:** add a small host-only row partition helper under `kernels/`, `kernels/tests/host_contracts.cpp`, `kernels/tests/cuda_correctness.cpp`, `CMakeLists.txt` if a new source is used.
- **Why:** the current GPU test has an inline partition formula, while host tests only validate individual ranges.
- **Change:** factor partition generation into one pure helper and reject M≤0, S≤0, or S>M. Have the GPU test consume those generated ranges.
- **Status:** implemented and host-tested for M=17 and S=1/2/4/8/16, invalid S, and exact row coverage. The GPU correctness harness consumes the same generated ranges.

### P1 — Improve experiment fairness and numerical reporting

#### 4. Add a matched tiled row-sliced baseline

- **Files:** add `kernels/reference/gemm_rows_tiled.cu`; update `kernels/include/rtmlir/kernels.cuh`, `CMakeLists.txt`, and `kernels/tests/cuda_correctness.cpp`.
- **Why:** K2 uses shared-memory tiling while K3 uses naive GEMM; comparing them confounds tiling with slicing.
- **Change:** implement tiled GEMM over a validated output-row range, retaining complete K reduction and M/N/K tails. Keep K1 vs K3 as a separate comparison for pure slicing.
- **Status:** implemented and compiled for `sm_87`; the encoded `(17,13,7)` sliced GPU fixture passed for 1/2/4/8/16 slices on 2026-12-07. Broader correctness and performance comparisons remain open.

#### 5. Define numerical error metrics explicitly

- **Files:** `kernels/tests/test_support.hpp`, `kernels/tests/cuda_correctness.cpp`, `docs/M1_plan.md`.
- **Why:** the current metric floors the relative-error denominator near zero, so `max_rel_error` is actually a normalized error there. The K-scaled tolerance is provisional.
- **Change:** report max absolute error separately; either compute conventional relative error only where `|reference|` is above a stated threshold or rename the denominator-floored value `max_normalized_error`. Add deterministic near-zero, cancellation, and magnitude-range CPU fixtures. Retain the current tolerance only as a provisional bound until empirical GPU results justify it.
- **Status:** normalized metric name now accurately describes its denominator floor; max absolute error is reported independently. No GPU accuracy claim is made before device execution.

### P2 — GPU validation after a safe workload window

1. Re-check current containers and obtain an explicit non-conflicting GPU window; never stop `aisa-vla-orin`.
2. Query device name, compute capability, SM count, `maxGridSize`, and stream-priority range; record the raw output and environment snapshot.
3. Run K0, K1, K2, K3, and tiled-sliced correctness on the documented small and non-aligned shapes; include the new Grid Y boundary tests without allocating huge matrices.
4. Run Compute Sanitizer memcheck/racecheck/synccheck only after basic numerical correctness passes.
5. Capture Nsight timeline after correctness; keep CUDA Event time separate from CPU `CLOCK_MONOTONIC_RAW` time.

### P3 — Complete M1 scheduling experiments

- **Host model implemented:** one-in-flight dispatcher, FIFO/fixed-priority selection, fixed-slice logical replay, same-trace comparison, and modeled deadline flags are host-tested. This is not hardware evidence.
- Integrate a CUDA completion tracker that calls dispatcher completion only after an actual CUDA event/query confirms completion. Do not treat launch return as completion or CUDA stream priority as preemption.
- Add a fixed-seed arrival trace and compare unsliced FIFO, unsliced stream priority, fixed-priority boundary dispatch, and fixed slice counts under the same trace.
- Report HP response distribution/DMR, LP throughput, launch overhead, blocking proxy, utilization, and negative cases together.
- M1 is complete only with GPU correctness, observed boundary choice in a timeline, sanitizer evidence, and reproducible raw data. Do not claim WCET or hard real-time.

## Explicitly deferred

Runtime-adaptive resizing, cost model, MLIR pass/codegen, PREEMPT_RT, AUTOSAR, and SPE/FreeRTOS stay behind the M1/Core gates. Do not run `--gpu`, Compute Sanitizer, Nsight, or benchmarks while the existing GPU workload lacks a safe window.

## Source references

- Remote collaboration review: `SIG_compiler_project/log.md`, latest review entry dated 2026-12-03 13:53 KST.
- CUDA grid limits: [NVIDIA CUDA Programming Guide, Compute Capability Table 33](https://docs.nvidia.com/cuda/cuda-programming-guide/05-appendices/compute-capabilities.html). This currently served guide lists 65,535 for grid Y/Z at CC 8.7; verify the live device property in the later safe-window query.
- Project scope and M1 gate: `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` §§6.4, 8.3, 20–21.
