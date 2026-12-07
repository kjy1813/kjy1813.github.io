# M1 scheduler matrix follow-up: pre-registered 20-repetition run

**Protocol recorded:** 2026-12-07 19:48 KST, before follow-up GPU data collection.  
**Run:** 2026-12-07 19:54 KST; completed successfully in 16.3 seconds.  
**Status:** Complete; exploratory only.  
**Published source baseline:** `main` at `5c9a94bdac0e425c767f0c2a44124ae2166abaec`. The local canonical source tree has no Git commit of its own; this SHA identifies the preceding published baseline, not the exact edited runner used for this run.

## Test window and live environment check

- The user stated `aisa-vla-orin` was idle and explicitly authorized GPU use.
- Immediately before work, `rt-mlir-dev` and `aisa-vla-orin` were both `Up 10 hours`. `docker top aisa-vla-orin` showed only `sleep infinity`; no inference/simulation process appeared in that container.
- The host-mounted NVCC is CUDA 13.2.86. Compute Sanitizer is 2026.1.1.0. Nsight Systems 2025.6.3 still rejects CUDA Toolkit 13.2; this run will not change host packages or profiler configuration.
- These observations establish a user-authorized idle container window, not measured AISA service non-interference. No AISA latency, utilization, power, or thermal telemetry is collected by this experiment.

## Predeclared design

- LP tiled FP32 GEMM shapes: `(128,64,128)` and `(256,128,256)`.
- HP tiled FP32 GEMM shape: `(16,16,32)`.
- HP release delays after LP launch submission: 20 µs and 100 µs.
- Four policies: FIFO unsliced, host fixed-priority unsliced, CUDA low/high-priority streams unsliced, and fixed-priority LP row slicing into 16 kernels.
- Twenty measured repetitions per shape/release/policy cell: `2 × 2 × 4 × 20 = 320` rows. Repetition identifiers are 0–19 within each shape/release cell.
- One warm-up per policy per LP shape at the 20 µs release offset: 8 warm-up trials, excluded from the CSV statistics.
- Policy order rotates deterministically using the runner's existing `(order + repetition + configuration_index) % 4` rule. This is order balancing, not randomization.
- Input generation is deterministic and contains no pseudorandom seed: `make_gemm_sample()` derives values from fixed modular index formulas. Every measured LP and HP output must pass the existing CPU-reference tolerance.
- The runner emits a two-line configuration/environment preamble, per-trial correctness messages, then a CSV header and data. It records device name, compute capability, SM count, grid limits, CUDA runtime/driver-supported-CUDA versions, and stream-priority range. The output file name is `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv`; it is separate from the historical 80-row file.

## Analysis plan

**Primary comparison:** within the `(256,128,256)` LP / 20 µs HP-release cell, compare each repetition block's `fixed_sliced16` HP response against `fifo_unsliced`. Report the median paired difference (sliced minus FIFO), its interquartile range, and a bootstrap 95% interval over the 20 block differences. Treat this interval as exploratory and conditional on exchangeable repetition blocks; do not present it as proof of causality or policy superiority.

**Secondary summaries:** for every cell/policy, report count, median, interquartile range, min/max, and HP-before-LP count. Report CUDA stream span as a separate whole-sequence interval that includes inter-kernel idle gaps. Preserve all raw observations. Do not make p95/p99, WCET, deadline-miss-rate, generalization, or hard-real-time claims from 20 repetitions.

**Mandatory negative control:** retain `(128,64,128) @ 100 µs`, where the earlier five-repeat pilot observed that unsliced LP could finish before HP release while slicing extended LP lifetime without improving median HP response. Reassess this case without assuming the prior result repeats.

**Validation:** require 320 unique measured keys, 20 rows per cell, exact `hp_response_us == hp_complete_us - hp_release_us`, and passing output checks reported for all 320 LP/HP trials. The full matrix is not run under Compute Sanitizer because instrumentation changes timing; sanitizer evidence remains limited to the previously recorded correctness fixtures and smaller scheduler run.

## Results

- The runner exited 0. All 320 measured LP/HP trials completed their existing CPU-reference output checks.
- The clean CSV contains 320 rows, 320 unique trial keys, 20 rows in each of 16 cells, and zero HP-response arithmetic mismatches.
- `reports/m1_scheduler_matrix_followup_stdout_2026-12-07.log` preserves the exact 979-line runner stdout, including two metadata lines, per-trial correctness messages, the CSV header, and rows. A data-only CSV was extracted from the header and following rows with DuckDB `read_csv(..., skip=658, header=true)`; no observations were edited.
- Run metadata: device `Orin`, CC 8.7, 16 SMs, max grid `2147483647×65535×65535`, CUDA Runtime 13020, `cudaDriverGetVersion` result 13020, stream priority range -5 to 0, power mode `MODE_50W`.
- The `cudaDriverGetVersion` value is the CUDA version supported by the installed driver, **not** the installed driver package version. The exact driver release remains unknown.
- Scheduler runner source SHA-256: `db3c9e4d81727591b694a5cc3a6a0556777fbf6407ca8af662e7e1fd61ef9095`.
- Scheduler runner binary SHA-256: `e8848b8a282f6be4bf272c7df4081b79640635b272b51eccfe358a1b5fa3bb1f`.
- Clean raw CSV SHA-256: `2882817175f2a71818cf0c53a0a42ca103ae4711b3e82a5879f6ac3ca0a23e52`.
- Full stdout transcript SHA-256: `4ccf9e5fcfb3ef704d904b16447adc00edbfe053535e67ceab5a780b7a2e7fc1`.
- Reproduce row/key checks, cell summaries, and the predeclared paired bootstrap with `uv run reports/m1_scheduler_followup_analysis.py`.

Median host-observed HP response (µs; `n=20` per cell):

| LP shape | HP delay | FIFO | Host priority | CUDA priority | Fixed slice 16 |
|---|---:|---:|---:|---:|---:|
| 128×64×128 | 20 µs | 37 | 37.5 | 32.5 | 36.5 |
| 128×64×128 | 100 µs | 27.5 | 27.5 | 32 | 28 |
| 256×128×256 | 20 µs | 143 | 143 | 67 | 55.5 |
| 256×128×256 | 100 µs | 63 | 63 | 35 | 32.5 |

HP completed before LP completion (`count/20`, policy order FIFO/host-priority/CUDA-priority/sliced):

| LP shape | HP delay | FIFO | Host priority | CUDA priority | Fixed slice 16 |
|---|---:|---:|---:|---:|---:|
| 128×64×128 | 20 µs | 0/20 | 0/20 | 0/20 | 20/20 |
| 128×64×128 | 100 µs | 0/20 | 0/20 | 0/20 | 20/20 |
| 256×128×256 | 20 µs | 0/20 | 0/20 | 20/20 | 20/20 |
| 256×128×256 | 100 µs | 0/20 | 0/20 | 14/20 | 20/20 |

For the predeclared primary cell `(256,128,256) @ 20 µs`, the 20 within-repetition `fixed_sliced16 − fifo_unsliced` HP-response differences had median `-88 µs`, IQR `2 µs`, and a 20,000-resample percentile-bootstrap 95% interval of `[-88,-86.5] µs` using bootstrap seed `20261207`. Treat this as exploratory: trial order was deterministically rotated rather than randomized, blocks may not be exchangeable, and the interval is not a causal claim or proof of general policy superiority.

The negative control `(128,64,128) @ 100 µs` again showed no meaningful HP-response reduction from slicing: median 28 µs sliced versus 27.5 µs FIFO; HP-before-LP was 20/20 sliced versus 0/20 FIFO. Median CUDA stream span was 0.606 ms sliced versus 0.148464 ms FIFO (about 4.08×). This is a workload where slicing extends LP lifetime without a corresponding HP-response benefit.

In the primary large-shape/20-µs cell, median stream span was 0.867488 ms sliced versus 0.191040 ms FIFO (about 4.54×). CUDA priority streams also completed HP before LP in 20/20 trials in that cell; at 100 µs the ordering was mixed (14/20). Stream span includes inter-kernel idle gaps; it is not aggregate kernel-active time.

## Remaining limits

This is one Orin at one unmeasured power/thermal/background state, with two LP shapes, one HP shape, two release offsets, deterministic policy rotation, and 20 repetitions per cell. No Nsight timeline or AISA impact telemetry is produced. M1 remains incomplete until the project's remaining hardware and trace gates are satisfied.
