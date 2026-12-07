# M1 expanded GPU boundary correctness matrix

**Run time:** 2026-12-07 15:38 KST. The user had confirmed `aisa-vla-orin` was not running inference/simulation and authorized GPU work. The container was left running. This run validates numerical fixtures and sanitizer tools; it is not a benchmark.

## Fixture matrix

`rtmlir_cuda_correctness --gpu` ran K0 vector add and both K1 naive/K2 tiled GEMM on all nine shapes:

| M | N | K | Boundary purpose |
|---:|---:|---:|---|
| 1 | 1 | 1 | Minimum valid operation |
| 16 | 16 | 16 | Exact tile boundary |
| 17 | 17 | 17 | One past M/N/K tile boundary |
| 18 | 15 | 31 | M tail, N tail, K just below 32 |
| 128 | 64 | 128 | Mid-sized tiled LP case used in the timing matrix |
| 37 | 29 | 23 | Existing irregular reference case |
| 17 | 13 | 7 | Existing row-slice case |
| 5 | 7 | 3 | Small irregular case |
| 18 | 17 | 33 | M/N tails and K one past 32 |

K3 naive row slicing and K2-matched tiled row slicing ran for every listed shape and each applicable slice count in `{1,2,4,8,16,17,18,37}` satisfying `slice_count <= M`. This is 51 `(shape, slice_count)` combinations per sliced kernel, including single-row slices and `S=M` for tested M values. Every result passed the current CPU-reference tolerance. This remains a finite deterministic fixture set; it does not establish broad or cancellation-safe numerical bounds.

The K1/K2 maximum absolute errors reported for the nine shapes were `0`, `2.38419e-07`, `3.57628e-07`, `1.90735e-06`, `1.90735e-06`, `2.38419e-07`, `1.78814e-07`, `5.96046e-08`, and `9.53674e-07`, respectively, in the table order above. K3 and K2 row-sliced fixtures reported the same shape-specific maximum errors. The largest observed absolute error was `1.90735e-06`, for `(18,15,31)` and `(128,64,128)`. The acceptance tolerance remains provisional.

## Sanitizer

The expanded correctness executable was rerun under Compute Sanitizer 2026.1.1.0:

- memcheck: zero errors;
- racecheck: zero hazards, zero errors, zero warnings;
- synccheck: zero errors;
- initcheck: zero errors.

Each tool completed the expanded encoded comparisons. Sanitizer results apply to these fixtures and this binary, not arbitrary shapes, allocation provenance, or all pointer contracts.

## Reproduction and limits

- Command in the existing project dev container: `/workspace/build/m1/rtmlir_cuda_correctness --gpu`.
- Correctness binary SHA-256: `2fb3cd1572e1aeb796ff1627dba979014c68825731889806740ae73e2b170c1d`.
- Device properties from the same-day query: Orin, CC 8.7, 16 SMs, Grid Y max 65,535, CUDA Runtime 13.2. Driver version and exact module SKU were not captured.
- The `aisa-vla-orin` container remained running; the user said inference/simulation was not active. GPU utilization and service latency were not monitored.
- This was not a timing experiment. No Nsight capture, package change, power-mode change, or container lifecycle change was performed.

M1 remains incomplete: Nsight timeline evidence, broader workload coverage, uncertainty analysis, and AISA interference measurement remain open.
