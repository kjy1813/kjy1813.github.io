# M1 four-baseline HP/LP scheduler experiment

**Recorded:** 2026-12-07 12:39 KST. The user confirmed `aisa-vla-orin` was not running inference or simulation and authorized continued GPU use. The container remained running. This is a small exploratory experiment, not a general performance result.

## Design and reproducibility

- Device/runtime: Orin, CC 8.7, 16 SMs, CUDA Runtime 13.2 (`13020`); priority range greatest `-5`, least `0`.
- LP: tiled GEMM `(256,128,256)`. HP: tiled GEMM `(16,16,32)`. Both use deterministic project inputs and the double-accumulated CPU reference with the current provisional tolerance.
- Same request sequence: submit LP, release HP 20 µs after LP submission, and verify both outputs. Each policy had one warm-up and three measured repetitions; measured policy order rotated between repetitions.
- Input data used the deterministic `make_gemm_sample()` generator and the project's double-accumulated CPU reference with the provisional tolerance.
- B0 `fifo_unsliced`: one LP kernel and then one HP kernel, FIFO dispatcher, one in-flight default-stream request.
- B2 `host_priority_unsliced`: same unsliced work, host fixed-priority dispatcher and one in-flight default-stream request.
- B1 `cuda_priority_unsliced`: LP and HP submitted to independent nonblocking streams created at the queried least/greatest priorities. The LP kernel was not interrupted; priority is only a scheduling hint.
- B3 `fixed_sliced16`: fixed-priority one-in-flight dispatcher with LP split into 16 output-row kernels; HP is reconsidered after each observed LP completion.
- Trial binary SHA-256: `3c94b4844213aa8c76a965a3174c1c09e62aa52e8d15b7273f1efc48798377dc`. Inputs came from deterministic `make_gemm_sample()` and outputs used the provisional double-reference tolerance. No source commit SHA exists for the canonical worktree.
- Invocation: `/workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu` inside the existing project container.
- CPU offsets use `steady_clock`. The GPU event span brackets the stream work; for B1, an event dependency joins both streams before the end timestamp. Stream span includes idle gaps and is not aggregate active-kernel time.

## Raw results

The complete twelve measured rows are in `reports/m1_scheduler_4baseline_raw_2026-12-07.csv`.

| Repetition | Policy | HP release (us) | HP submitted/admitted (us) | HP complete observed (us) | HP response (us) | LP complete observed (us) | GPU stream span (ms) |
|---:|---|---:|---:|---:|---:|---:|---:|
| 0 | fifo_unsliced | 72 | 77 | 216 | 144 | 188 | 0.211296 |
| 0 | host_priority_unsliced | 61 | 65 | 206 | 145 | 179 | 0.201376 |
| 0 | cuda_priority_unsliced | 53 | 54 | 120 | 67 | 181 | 0.165536 |
| 0 | fixed_sliced16 | 61 | 65 | 92 | 31 | 512 | 0.506528 |
| 1 | host_priority_unsliced | 44 | 45 | 186 | 142 | 160 | 0.184992 |
| 1 | cuda_priority_unsliced | 46 | 46 | 112 | 66 | 173 | 0.161344 |
| 1 | fixed_sliced16 | 45 | 47 | 99 | 54 | 880 | 0.879872 |
| 1 | fifo_unsliced | 43 | 44 | 186 | 143 | 160 | 0.187168 |
| 2 | cuda_priority_unsliced | 46 | 47 | 115 | 69 | 173 | 0.159808 |
| 2 | fixed_sliced16 | 47 | 49 | 100 | 53 | 898 | 0.898080 |
| 2 | fifo_unsliced | 51 | 55 | 198 | 147 | 170 | 0.195104 |
| 2 | host_priority_unsliced | 58 | 62 | 164 | 106 | 142 | 0.160576 |

Three-sample descriptive median HP response: FIFO **144 µs**, host priority **142 µs**, CUDA priority streams **67 µs**, fixed slicing **54 µs**. Median GPU stream span: **0.195104 ms**, **0.186592 ms**, **0.161344 ms**, and **0.881888 ms**, respectively. Thus this small sample showed earlier HP completion for CUDA-priority and sliced variants, while 16-slicing incurred roughly 5.5× the priority-stream sequence span. These are exploratory medians, not statistically supported performance claims.

The unsliced FIFO and host-priority runs behaved similarly, as expected when an LP kernel is already in flight and HP waits for completion. CUDA priority and slicing completed HP before observed LP completion in all three trials. This is bounded observed ordering for these kernels and this trace, not in-flight preemption or a general priority guarantee.

The earlier two-policy pilot remains available at `reports/m1_scheduler_gpu_raw_2026-12-07.csv` and is not overwritten. It used only host fixed-priority unsliced and fixed slicing.

## Validation and tooling

- All LP and HP outputs passed CPU-reference checks on every warm-up and measured trial.
- CTest passed 3/3; CLI help and invalid-option paths were checked without GPU launch.
- Compute Sanitizer memcheck, racecheck, synccheck, and initcheck passed on the four-baseline runner; all reported zero errors, with racecheck reporting zero hazards.
- Nsight Systems 2025.6.3 refused the mounted CUDA 13.2 Toolkit pairing. No timeline was captured.
- AISA remained running. The user reported no inference/simulation was active, but its GPU utilization, request latency, power, and thermal impact were not monitored.

## Limits and next gate

This run used one Orin, one shape pair, one 20 µs release offset, three measured repetitions, and no AISA-side measurement. The stream-span metric includes idle gaps. The CUDA priority baseline is not a fair guarantee of priority behavior beyond this request/shape ordering, and no profile timeline was available. Keep the negative/variable outcomes and do not claim general latency improvement, throughput acceptability, WCET, hard real-time, or preemption. Next: capture a compatible Nsight timeline, predeclare a broader matrix of shapes/release offsets/slice sizes, increase repetitions, and monitor interference if non-interference is claimed.
