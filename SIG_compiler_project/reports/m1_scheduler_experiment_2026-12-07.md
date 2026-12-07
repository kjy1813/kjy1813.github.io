# M1 HP/LP completion-boundary experiment

> **Historical two-policy pilot:** This earlier run compared only host-priority unsliced and fixed slicing. The follow-up four-baseline report adds FIFO and CUDA priority streams without replacing this pilot or its raw CSV.

> **Historical two-policy pilot:** This earlier run compared only host-priority unsliced and fixed slicing. The follow-up four-baseline report adds FIFO and actual CUDA priority streams without replacing this pilot or its raw CSV.

**Run time:** 2026-12-07 KST. The user confirmed the active `aisa-vla-orin` container was not running inference or simulation and authorized GPU use. The container remained running throughout. This is a small exploratory experiment, not a general performance result.

## Reproducible setup

- Device: Orin, compute capability 8.7, 16 SMs; CUDA Runtime 13.2 (`13020`). Device Grid limits from the same session: `2147483647 x 65535 x 65535`.
- Stream priority range query: greatest `-5`, least `0`. This experiment used the default stream; it did not compare priority streams.
- Low-priority workload: tiled FP32 GEMM `(M,N,K)=(256,128,256)`.
- High-priority workload: tiled FP32 GEMM `(16,16,32)`.
- Policies: fixed-priority dispatcher, one in-flight kernel, LP unsliced versus LP split into 16 equal output-row slices using the K2-matched tiled-sliced kernel. HP is admitted 20 microseconds after the first LP launch submission.
- Warm-up: one unsliced and one 16-slice trial, not included in raw rows. Three measured repetitions alternated policy order.
- Input generation: deterministic project helper (`lhs[i]=(((17*i)%23)-11)/11`, `rhs[i]=(((13*i)%19)-9)/9`); outputs checked against its double-accumulated CPU reference using the current provisional tolerance.
- Experiment binary SHA-256: `2d786ff084cc5420f7cb5d939ebbf2f10dfafba3b81e4d4eee60f9cc6c881c72`. The working tree has no project commit, so no commit SHA is available.
- Invocation: `/workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu` inside the existing project dev container.
- GPU stream span uses CUDA timing events around the entire sequence. It includes idle gaps between launches and is not aggregate active-kernel time. CPU HP completion is timestamped when the host observes event completion; it includes event-poll and host scheduling delay.

## Raw results

The complete six measured rows are in `reports/m1_scheduler_gpu_raw_2026-12-07.csv`.

| Repetition | Policy | HP release (us) | HP admitted (us) | HP dispatch (us) | HP complete observed (us) | HP response from release (us) | LP complete observed (us) | GPU stream span (ms) |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | unsliced | 65 | 76 | 114 | 119 | 54 | 109 | 0.114272 |
| 0 | fixed_sliced16 | 60 | 77 | 111 | 116 | 56 | 480 | 0.496864 |
| 1 | fixed_sliced16 | 59 | 63 | 82 | 88 | 29 | 503 | 0.547904 |
| 1 | unsliced | 59 | 63 | 120 | 126 | 67 | 108 | 0.121568 |
| 2 | unsliced | 62 | 67 | 122 | 129 | 67 | 110 | 0.123904 |
| 2 | fixed_sliced16 | 62 | 65 | 84 | 92 | 30 | 569 | 0.564480 |

The three-sample descriptive median HP response was 67 us unsliced versus 30 us sliced. Median GPU stream span was 0.121568 ms versus 0.547904 ms, about 4.51x for slicing. One pair showed no HP response improvement (54 us versus 56 us). These tiny samples, host-observed completion timestamps, and a single fixed trace do **not** establish a robust improvement or a causal performance claim. They do show the intended dispatcher behavior occurred: HP was selected after an LP completion boundary while the LP request was unfinished in the sliced runs.

Both LP and HP outputs passed the existing CPU-reference tolerance in all measured trials. The tolerance is provisional.

## Sanitizer and profiler

- Existing K0–K3 correctness harness: Compute Sanitizer 2026.1.1.0 passed memcheck, racecheck (0 hazards), synccheck, and initcheck; all four reported zero errors.
- Scheduler experiment: memcheck passed with zero errors; LP and HP outputs passed in each warm-up/measured run under the sanitizer. Sanitized timing rows are intentionally excluded because instrumentation changes timing.
- Nsight Systems was present as version 2025.6.3, but `nsys profile` refused to run: “hasn't been installed with CUDA Toolkit 13.2.” No Nsight trace was produced; no package or system change was attempted.

## Interference and evidence limits

The user reported that no inference or simulation was active in `aisa-vla-orin`; the container and its peer process remained present. GPU utilization, AISA request latency, and power/thermal effects were not monitored. Therefore AISA-side impact is unmeasured. This experiment is limited to a single Orin, one GEMM pair, one release offset, three paired repetitions, serialized default-stream execution, and host-observed completion. It does not establish stream-priority behavior, WCET, hard real-time behavior, broad numerical correctness, or a general performance benefit.

## Next M1 gates

Resolve the Nsight/CUDA Toolkit compatibility without changing host software, capture an actual kernel/dispatch timeline, collect a larger fixed-seed workload matrix with more repetitions and uncertainty, and measure AISA-side impact when needed. M1 is not complete until correctness, sanitizer, observed GPU boundaries, and reproducible timing evidence satisfy the project specification.
