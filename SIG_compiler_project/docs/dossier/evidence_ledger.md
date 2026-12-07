# Evidence Ledger

This ledger distinguishes implementation from test evidence. Each result applies only to its named surface, fixture, tool, and run.

## Build and host evidence

| Item | Status | Evidence / boundary |
|---|---|---|
| Project CMake/Ninja build, CUDA 13.2.86, `sm_87` | Passed | Built in existing `rt-mlir-dev` container. This is target compilation, not runtime compatibility on other hosts. |
| Host CTest | Passed 3/3 | `host_contracts`, `scheduler_tests`, `cuda_completion_tests`; no GPU launch in CTest. |
| Host partition invariant sweep | Passed | All valid `1 <= slices <= rows <= 257`; contiguous non-empty coverage `[0,M)`, no gaps/overlaps. |
| Completion-state classification | Passed | `cudaSuccess`, `cudaErrorNotReady`, async error, unrecorded state. |
| Dispatcher error transitions | Passed | Pending does not complete; matching failure retires only its request; stale failure is rejected; valid completion drains. |
| CLI surfaces | Passed | Correctness/completion/scheduler GPU harnesses support `--help`; invalid options return status 2 without launching GPU work. |

## GPU correctness and device evidence

| Item | Status | Evidence / boundary |
|---|---|---|
| Device/runtime | Queried | Device name `Orin`, CC 8.7, 16 SMs, max grid X/Y/Z `2147483647/65535/65535`, runtime encoding 13020. Driver version was not queried. |
| Stream priority range | Queried and exercised | Greatest `-5`, least `0`; CUDA priority streams were included in both the four-baseline trial and the two-shape/two-offset matrix. This does not establish general priority behavior; priorities remain hints, not preemption. |
| K0 | Passed | Exact output for encoded vector fixtures, including completion-path vector add. |
| K1 naive GEMM | Passed | Nine encoded shapes including minimum, exact tile, M/N/K tails, and irregular cases; see boundary matrix report. |
| K2 tiled GEMM | Passed | Same nine encoded shapes. |
| K3 row-sliced GEMM | Passed | Applicable counts from 1/2/4/8/16/17/18/37 across tested M values, including `S=M`. |
| K2 matched tiled row-sliced | Passed | Same expanded shape/slice matrix. |
| Numerical bounds | Provisional | Max absolute errors are in `reports/m1_gpu_completion_and_correctness_2026-12-07.md`. Tolerance is `8*FLT_EPSILON*K*(1+|reference|)` and not validated over broad magnitudes/cancellation cases. |

## Sanitizer, timing, and profiler evidence

| Tool/measurement | Status | Evidence / boundary |
|---|---|---|
| Compute Sanitizer memcheck | Passed | Expanded K0–K3 boundary matrix and an earlier single-shape four-baseline runner, 0 reported errors. Neither scheduler workload matrix (80 or 320 trials) was sanitizer-run. |
| Compute Sanitizer racecheck | Passed | Expanded correctness and earlier single-shape scheduler harnesses; 0 hazards / 0 warnings. The 80- and 320-trial matrices were not run under sanitizer. |
| Compute Sanitizer synccheck | Passed | Expanded correctness and earlier single-shape scheduler harnesses, 0 errors. The 80- and 320-trial matrices were not run under sanitizer. |
| Compute Sanitizer initcheck | Passed | Expanded correctness and earlier single-shape scheduler harnesses, 0 errors. The 80- and 320-trial matrices were not run under sanitizer. |
| Event-driven dispatcher | Narrow GPU path passed | One K0 launch → event record → explicit device sync → event query → dispatcher complete. The standalone completion harness uses synchronization before query. |
| Scheduler event polling | Exploratory GPU test passed | FIFO/host-priority/sliced runner polls completion on the default stream; the CUDA priority baseline uses two nonblocking priority streams and a completion join. One in-flight policy; the expanded matrix uses two release offsets. |
| Completion-boundary event trace | Passed for one diagnostic trial | 70 host `steady_clock` events show `cudaEventQuery` completion, dispatcher completion, and the next dispatch decision; HP was selected after LP slice 0 completed. This is application tracing, not a GPU profiler timeline. |
| HP/LP timings | Exploratory | Latest four-baseline follow-up: two LP shapes, two release offsets, 20 repetitions per cell (320 rows). `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv` is authoritative; full stdout is retained separately. Host completion timestamp includes query/poll scheduling delay. The paired bootstrap interval is exploratory, not causal evidence. |
| GPU stream span | Exploratory | CUDA events bracket the whole launch sequence; includes idle gaps between launches, not aggregate kernel-active time. |
| Nsight Systems | Bounded trace passed with temporary CLI | Installed 2025.6.3 refused CUDA 13.2. The official JetPack 7.2.1/L4T 39.2.1 Nsight 2026.3.1 package was extracted under `/tmp` and run from the dev container without package installation. One `.nsys-rep` exists for the fixed-sliced trace scenario; no broad profile matrix exists. |
| AISA impact / contention | Unknown | User said no inference or simulation was active. Utilization and request latency were not monitored. |

## Not implemented or not established

- MLIR pass, legality/alias analysis, transformed IR, generated NVVM/PTX/CUBIN, compiler-to-runtime manifest.
- CUDA priority-stream behavior beyond the two tested LP shapes/release offsets and controlled in-flight concurrency 1/2/4.
- cuBLAS/cuBLASLt baseline.
- Broad shape/tail/cancellation tests, independent-host reproduction, statistical confidence intervals, p95/p99 conclusions.
- AISA workload interference, device driver version, power/thermal stability, GPU utilization.
- Cost model, DATS, adaptive resizing, deadline admission, actual deadline-miss ratios.
- PREEMPT_RT, AUTOSAR Adaptive implementation, SPE/FreeRTOS firmware or IVC.
- Novelty, WCET, hard-real-time behavior, safety certification, or general performance benefit.
