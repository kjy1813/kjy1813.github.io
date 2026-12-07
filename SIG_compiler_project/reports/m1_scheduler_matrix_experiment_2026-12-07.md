# M1 scheduler workload/release-offset matrix

**Recorded:** 2026-12-07 15:39 KST. The user confirmed the active `aisa-vla-orin` container was not running inference/simulation and authorized GPU work. Its workload impact was not monitored. This is an exploratory matrix, not a performance guarantee.

## Matrix design

- LP tiled FP32 GEMM shapes: `(128,64,128)` and `(256,128,256)`.
- HP tiled FP32 GEMM shape: `(16,16,32)`.
- HP release delays after LP launch submission: 20 µs and 100 µs.
- Policies: FIFO unsliced; host fixed-priority unsliced; CUDA low/high-priority streams unsliced; fixed-priority LP output-row slicing into 16 kernels.
- Five measured repetitions per shape/release/policy cell, with policy order rotated. Each LP shape received one warm-up per policy at the 20 µs offset.
- Inputs used the deterministic project sample generator, and each LP/HP output was checked against the double-accumulated CPU reference with the provisional tolerance.
- The 80-row CSV was checked: 80 unique `(shape,release,policy,repetition)` keys, five repetitions per cell, and no mismatch between HP response and `hp_complete_us - hp_release_us`.
- Runner binary SHA-256: `0c20114b7035786e30dfebc5c97d365013d72a870e53490dc565108ea7ce36ed`.
- Invocation: `/workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu` in the existing project container.

Raw observations: `reports/m1_scheduler_matrix_raw_2026-12-07.csv`.

## Descriptive summaries

Median host-observed HP response (microseconds):

| LP shape | HP delay | FIFO | Host priority | CUDA priority | Fixed slice 16 |
|---|---:|---:|---:|---:|---:|
| 128×64×128 | 20 µs | 37 | 38 | 33 | 38 |
| 128×64×128 | 100 µs | 28 | 29 | 33 | 31 |
| 256×128×256 | 20 µs | 145 | 144 | 66 | 57 |
| 256×128×256 | 100 µs | 64 | 64 | 35 | 33 |

Median CUDA stream span (milliseconds; serial cases include inter-kernel gaps):

| LP shape | HP delay | FIFO | Host priority | CUDA priority | Fixed slice 16 |
|---|---:|---:|---:|---:|---:|
| 128×64×128 | 20 µs | 0.086816 | 0.082144 | 0.086816 | 0.610112 |
| 128×64×128 | 100 µs | 0.157024 | 0.155232 | 0.151328 | 0.609696 |
| 256×128×256 | 20 µs | 0.197216 | 0.196928 | 0.172832 | 0.876416 |
| 256×128×256 | 100 µs | 0.198624 | 0.198464 | 0.171904 | 0.881472 |

HP completed before LP completion in policy order FIFO/host-priority/CUDA-priority/sliced: `0/5, 0/5, 0/5, 5/5` for `128×64×128 @ 20 µs`; the same counts for `128×64×128 @ 100 µs`; `0/5, 0/5, 5/5, 5/5` for `256×128×256 @ 20 µs`; and `0/5, 0/5, 2/5, 5/5` for `256×128×256 @ 100 µs`.

For the small LP shape at 100 µs, the unsliced LP had already completed before HP release. Slicing kept LP active longer, so HP could finish before the sliced LP, but HP response stayed similar while stream span grew about 4×. This is a negative example where creating boundaries adds overhead without reducing baseline blocking. For the large shape at 20 µs, both CUDA priority streams and fixed slicing completed HP before LP in all five observations. At 100 µs the priority-stream ordering was mixed; that matches the expectation that stream priorities are hints and do not preempt a running kernel.

Five repeats per cell are still too few for confidence intervals or p95/p99 conclusions. These medians and order counts are descriptive only. Do not claim causality or general performance improvement.

## Validation and limits

- All 80 LP/HP outputs passed their CPU-reference checks.
- CTest passed 3/3. The expanded correctness matrix was separately checked under all four Compute Sanitizer tools. The 80-trial experiment itself was not rerun under Sanitizer; the earlier single-shape four-baseline runner did pass all four tools.
- Nsight Systems 2025.6.3 refused the CUDA 13.2 pairing; no kernel timeline was captured.
- The user stated `aisa-vla-orin` was idle of inference/simulation. GPU utilization, AISA latency, power, and thermal behavior were not monitored.
- The test runner's binary stream interval contains idle gaps. Host timestamps include query and scheduling delay. Exact driver version remains unrecorded.

Next: increase repetitions after predeclaring a statistical plan, add more LP/HP shapes, resolve profiler compatibility without host package changes, and measure AISA impact if non-interference is to be claimed. M1 is still incomplete.
