# M1 Kernel Baseline: Implementation and Compile Evidence

**Updated:** 2026-12-06 KST  
**State:** K0–K3 and the host-only logical scheduler model compile; GPU numerical tests and hardware scheduler experiments are still pending.

> **2026-12-07 update:** The above is a historical snapshot. Encoded GPU correctness and the new short HP/LP boundary experiment have since run; see `reports/m1_gpu_completion_and_correctness_2026-12-07.md` and `reports/m1_scheduler_experiment_2026-12-07.md`. M1 remains incomplete.

## Implemented

- K0 vector add with host-side pointer/count validation.
- K1 naive FP32 row-major GEMM.
- K2 16×16 shared-memory tiled GEMM with M/N/K tail handling.
- K3 output-row-sliced GEMM. Each launch computes the complete K reduction for its disjoint `[row_begin,row_end)` range; K-axis splitting is not used.
- `GemmView`, `VectorAddView`, and `RowRange` launch contracts with host-only validation.
- CMake targets `rtmlir_kernels`, `rtmlir_host_contracts`, and `rtmlir_cuda_correctness`; CUDA target is `sm_87`.
- Deterministic CPU reference cases: `(M,N,K) = (37,29,23), (17,13,7), (5,7,3)`. The K3 harness encodes slice counts 1/2/4/8/16 on M=17, including one-row slices.
- The CUDA correctness executable requires explicit `--gpu`; default and `--help` paths do not launch kernels. CTest runs host contracts and the CUDA-free logical scheduler model.
- CUDA-independent `SerialDispatcher` and logical-time replay compare FIFO unsliced, fixed-priority unsliced, and fixed-priority sliced policies. These are unitless host scenarios, not CUDA timing or GPU scheduling evidence.

## Verification performed

Commands were executed inside `rt-mlir-dev`; builds used one Ninja job and wrote build artifacts to `/tmp/rt-mlir-m1-build`, not the project tree.

```bash
cmake -S /workspace -B /tmp/rt-mlir-m1-build -G Ninja -DCMAKE_CUDA_ARCHITECTURES=87
cmake --build /tmp/rt-mlir-m1-build --parallel 1
ctest --test-dir /tmp/rt-mlir-m1-build --output-on-failure
/tmp/rt-mlir-m1-build/rtmlir_scheduler_tests
/tmp/rt-mlir-m1-build/rtmlir_cuda_correctness --help
/usr/local/cuda-13.2/bin/cuobjdump --list-elf /tmp/rt-mlir-m1-build/rtmlir_cuda_correctness
```

- CMake identified GCC 13.3.0 and NVCC 13.2.86; all CUDA and C++ targets built.
- CTest: `host_contracts` and `scheduler_tests` passed (2/2). Neither test queries or launches the GPU.
- `--help` printed usage; an unknown option returned exit status 2.
- `cuobjdump` found four `sm_87` cubins in the correctness executable.
- No CUDA Runtime device query, kernel launch, performance measurement, Nsight capture, or Compute Sanitizer run was performed.

## Host logical scheduling model

The replay harness uses unitless logical time and models completion only after the configured slice cost. It confirms that an HP request arriving during an LP slice cannot preempt it, but can be selected at the next fixed-slice boundary. In the deterministic test trace, LP uses four costs of 5 ticks and HP arrives at tick 6 with a 2-tick cost: both unsliced baselines dispatch HP after LP completes at tick 20, while fixed-priority slicing dispatches HP at tick 10. These values are test-model ticks only and must not be interpreted as measured GPU latency or improvement.

The GEMM test tolerance is currently `8 * FLT_EPSILON * K * (1 + |reference|)`. It is a provisional shape/reduction-scaled threshold and is not empirically validated until the GPU correctness tests run.

## Remaining M1 gate

The AISA inference container remains active. After a safe, non-conflicting GPU test window is confirmed, run `rtmlir_cuda_correctness --gpu`, validate all outputs and slice coverage, then collect CUDA Event and CPU monotonic timings plus Nsight timeline evidence. Do not describe compile-only success as runtime correctness or performance improvement.
