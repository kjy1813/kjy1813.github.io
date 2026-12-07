# Project History and Decision Timeline

This is a project-level chronology compiled from dated reports, the latest available GitHub Pages `log.md`, source changes, and observed command output. It is not a verbatim chat transcript. Old negative statements remain valid for their dates and are superseded only for the exact later-tested cases.

## 2026-12-03 — M0 snapshot and initial M1 implementation

- Read-only environment inventory recorded AGX Orin Developer Kit, L4T 39.2.1, Ubuntu 24.04.4, `6.8.12-1021-tegra`, aarch64, CUDA Toolkit 13.2.86, CUDA packages 13.2.2, and `sm_87` compiler target availability. Exact module SKU remained unknown.
- The host had no installed LLVM/MLIR tools in the expected paths. LLVM/MLIR + NVVM/CUDA compatibility was deliberately left open rather than guessed.
- A project container based on Ubuntu 24.04 ARM64 was created because no matching public R39.2.1 L4T base image was found. It mounts host CUDA 13.2 read-only; it is host-specific and does not isolate GPU use.
- K0 vector add, K1 naive GEMM, K2 tiled GEMM, K3 row-sliced GEMM, input contracts, a CPU reference, and a GPU-opt-in correctness CLI were implemented. Initial build evidence showed `sm_87` compilation only; GPU runtime was not yet validated.
- The latest remote collaborator log contains a static M1 code review. Its highest-risk findings were missing GPU scheduling evidence, incomplete proof of pointer allocation validity, non-matched K2/K3 performance comparisons, fixed Grid Y boundary handling, provisional numerical tolerance, insufficient edge coverage, and no completion-driven scheduler. The fixed `sm_87` Grid Y guard and matched tiled row-sliced baseline were subsequently present in the canonical source; other concerns remain as stated in the evidence ledger.

## 2026-12-04 to 2026-12-06 — Core-first scope and host scheduler

- The project kept M0 → M1 → M2 → M3 ordering. PREEMPT_RT, AUTOSAR Adaptive, and SPE/FreeRTOS remain important final integration goals, but cannot be used to bypass the GPU/compiler/runtime Core.
- User priority: those later integrations should address measurable problems, with baselines, root-cause evidence, bounded interventions, before/after results, and preserved regressions. See `docs/problem_discovery_and_improvement.md`.
- A CUDA-independent `SerialDispatcher` and logical-time replay were added. Host tests cover FIFO/fixed priority, same-time arrivals, slice boundary selection, invalid traces, overflow, deadlines, and determinism. Their times are unitless model values, not GPU microseconds.
- A proposal document for K4 2D tile-range GEMM, DATS, SA-LLF, QAPS, and SHMP was added. All are proposals only; implementation, novelty, and benefits are unproven. It is in `docs/advanced_algorithm_kernel_research_plan.md`.
- An independent review consultant (Metis) timed out during attempted plan review. No Metis approval or review receipt exists; planning must not claim otherwise.

## 2026-12-07 — Host partition, CUDA completion, and bounded GPU evidence

1. **Host contracts expanded:** exact row-partition coverage was checked for every `1 <= S <= M <= 257`, plus invalid range and boundary cases. Build, CTest, and direct host contract execution passed.
2. **CUDA completion groundwork:** a timing-disabled CUDA event wrapper classifies unrecorded, pending, complete, and failed states. `complete_dispatch_if_ready()` advances only on successful completion and fails the matching request on asynchronous error. Stale failure tokens are rejected without changing a different in-flight request.
3. **Completion-path GPU smoke:** with explicit user authorization, the device reported `Orin`, CC 8.7, 16 SMs, Grid limits `2147483647 x 65535 x 65535`, CUDA Runtime encoding `13020` (13.2). One K0 vector add was followed by an event record, explicit synchronization, event query, and dispatcher completion. This verifies a narrow path, not an asynchronous scheduler loop.
4. **GPU correctness:** the encoded K0–K3 and matched tiled-sliced fixtures passed. K1/K2 covered `(37,29,23)`, `(17,13,7)`, `(5,7,3)`; K3/tiled-sliced covered `(17,13,7)` with 1/2/4/8/16 slices. The provisional FP32 tolerance and limited fixture set remain important qualifications.
5. **Compute Sanitizer:** correctness fixtures passed memcheck, racecheck (0 hazards), synccheck, and initcheck. The scheduler experiment later passed memcheck. Instrumented times are not included in primary raw timing.
6. **Completion-boundary experiment:** an opt-in runner executed one-in-flight fixed-priority trials, tiled GEMM LP vs smaller tiled GEMM HP, unsliced vs 16 row slices, with a fixed 20 µs HP release delay and three alternating-order repetitions. It observed dispatch only after event-confirmed boundaries and validated both outputs. Raw rows: `reports/m1_scheduler_gpu_raw_2026-12-07.csv`.
7. **Exploratory result:** median host-observed HP response was 67 µs unsliced vs 30 µs sliced, but median GPU stream span (including idle gaps) was 0.121568 ms vs 0.547904 ms (~4.51×). One pair had no HP response benefit. Three repetitions on one workload cannot establish robust improvement.
8. **Profiler failure:** Nsight Systems 2025.6.3 was present but refused to run with the mounted CUDA 13.2 Toolkit. No profiler trace exists. No host packages or system components were changed.
9. **Workload caveat:** user clarified `aisa-vla-orin` was not running inference/simulation and authorized GPU use. The container remained up. AISA-side GPU utilization, latency, power, or thermal impact was not monitored, so non-interference is unknown.
10. **Four-baseline extension:** FIFO unsliced and host-priority unsliced were added beside CUDA priority-stream unsliced and fixed 16-slice dispatch. The latest raw run is preserved in `reports/m1_scheduler_4baseline_raw_2026-12-07.csv`; the earlier two-policy pilot remains in its original CSV as a separate iteration.
11. **Priority-stream validation:** the four-policy run and its memcheck/racecheck/synccheck/initcheck passes completed after factoring shared GPU trial support. Priority-stream and slicing cases completed HP before LP in this three-repetition fixture, but the workload/sample scope remains too limited for a general claim.
12. **Four-baseline medians:** HP response was 144/142/67/54 µs for FIFO/host-priority/CUDA-priority/fixed-slice. Median stream spans were 0.195104/0.186592/0.161344/0.881888 ms. The sliced span is much longer; these are exploratory outcomes, not a performance guarantee.
13. **Expanded correctness boundaries:** K1/K2 were rerun on nine shapes covering minimum, exact 16×16 tile, one-past-tile M/N/K tails, a mid-sized shape, and irregular cases. K3 and tiled row-sliced were rerun across 51 applicable `(shape,slice-count)` combinations per kernel from counts 1/2/4/8/16/17/18/37, including `S=M`. The enlarged harness passed all four Compute Sanitizer tools; exact fixtures, errors, and binary hash are in `reports/m1_gpu_boundary_matrix_2026-12-07.md`.
14. **Workload/release matrix:** the four scheduler baselines were run for LP shapes `(128,64,128)` and `(256,128,256)`, HP release delays 20 and 100 µs, and five repetitions per cell (80 raw rows). Results show the fixed-slice cost and HP response depend on workload/release; see `reports/m1_scheduler_matrix_experiment_2026-12-07.md` and the raw CSV.
15. **Pre-registered workload/release follow-up:** repeated the same four-policy matrix 20 times per shape/release cell (320 rows) after building a runner option for the repetition count. Every trial passed its LP/HP CPU-reference checks and the raw-key/response-arithmetic checks passed. At `(256,128,256) @ 20 µs`, sliced HP response was 55.5 µs median versus FIFO 143 µs, while median CUDA stream span was 0.867488 ms versus 0.191040 ms. At the `(128,64,128) @ 100 µs` negative control, slicing did not improve median HP response and increased stream span about 4.08×. The paired bootstrap interval remains exploratory; no causality, p95/p99, or general policy superiority is claimed. See `reports/m1_scheduler_followup_20rep_2026-12-07.md`.

## Current interpretation

M1 now has expanded finite GPU shape/slice correctness, sanitizer, host-observed completion-boundary, CUDA priority-stream, and a 20-repetition workload/release follow-up. It still lacks Nsight timeline evidence, broader workload/shape coverage, reliable tail estimates, and AISA interference measurement. M1 is not complete. M2 compiler pass work has not started.

## 2026-12-07 17:41 KST — Portable source history archive

- Reconciled the M1 plan and reproduction notes with the latest nine-shape correctness run and 80-row scheduler matrix; the original eight-shape and 12-row runs remain identified as historical evidence.
- Added a source-only archive under `history/2026-12-07/` containing the complete project-path commit patches through the published baseline, before/after source snapshots, the continuation diff, and checksums. The baseline is publication branch commit `7d827adc5467d81956d4c659b3dc1063e333ef26`; current continuation files are applied over that baseline.
- This was documentation/archive work only. No build, test, GPU query, or GPU launch was performed. Markdown LSP is not configured. The 80-row experiment itself was not run under Compute Sanitizer; M1 remains incomplete.
