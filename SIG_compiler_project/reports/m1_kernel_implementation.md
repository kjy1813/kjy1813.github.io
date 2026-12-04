# M1 Kernel Baseline: Implementation and Compile Evidence

**Updated:** 2026-12-03 11:51 KST  
**State:** K0–K3 implemented and compiled for `sm_87`; GPU numerical tests and scheduler experiments are still pending.

## Implemented

- K0 vector add with host-side pointer/count validation.
- K1 naive FP32 row-major GEMM.
- K2 16×16 shared-memory tiled GEMM with M/N/K tail handling.
- K3 output-row-sliced GEMM. Each launch computes the complete K reduction for its disjoint `[row_begin,row_end)` range; K-axis splitting is not used.
- `GemmView`, `VectorAddView`, and `RowRange` launch contracts with host-only validation.
- CMake targets `rtmlir_kernels`, `rtmlir_host_contracts`, and `rtmlir_cuda_correctness`; CUDA target is `sm_87`.
- Deterministic CPU reference cases: `(M,N,K) = (37,29,23), (17,13,7), (5,7,3)`. The K3 harness encodes slice counts 1/2/4/8/16 on M=17, including one-row slices.
- The CUDA correctness executable requires explicit `--gpu`; default and `--help` paths do not launch kernels. CTest runs host contracts only.

## Verification performed

Commands were executed inside `rt-mlir-dev`; builds used one Ninja job and wrote build artifacts to `/tmp/rt-mlir-m1-build`, not the project tree.

```bash
cmake -S /workspace -B /tmp/rt-mlir-m1-build -G Ninja -DCMAKE_CUDA_ARCHITECTURES=87
cmake --build /tmp/rt-mlir-m1-build --parallel 1
ctest --test-dir /tmp/rt-mlir-m1-build --output-on-failure
/tmp/rt-mlir-m1-build/rtmlir_cuda_correctness --help
/usr/local/cuda-13.2/bin/cuobjdump --list-elf /tmp/rt-mlir-m1-build/rtmlir_cuda_correctness
```

- CMake identified GCC 13.3.0 and NVCC 13.2.86; all CUDA and C++ targets built.
- CTest: `host_contracts` passed (1/1). This test does not query or launch the GPU.
- `--help` printed usage; an unknown option returned exit status 2.
- `cuobjdump` found four `sm_87` cubins in the correctness executable.
- No CUDA Runtime device query, kernel launch, performance measurement, Nsight capture, or Compute Sanitizer run was performed.

The GEMM test tolerance is currently `8 * FLT_EPSILON * K * (1 + |reference|)`. It is a provisional shape/reduction-scaled threshold and is not empirically validated until the GPU correctness tests run.

## Remaining M1 gate

The AISA inference container remains active. After a safe, non-conflicting GPU test window is confirmed, run `rtmlir_cuda_correctness --gpu`, validate all outputs and slice coverage, then collect CUDA Event and CPU monotonic timings plus Nsight timeline evidence. Do not describe compile-only success as runtime correctness or performance improvement.
