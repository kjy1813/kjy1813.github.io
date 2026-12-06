# Failures, Corrections, and Open Questions

This record intentionally keeps failed attempts and negative results. It separates corrected engineering issues from unresolved research and environment blockers.

## Corrected implementation/build failures

| When / context | Failure | Correction / outcome |
|---|---|---|
| Documentation retrieval | `raw.githubusercontent.com` URL for `log.md` returned HTTP 404. | Switched to the known GitHub Pages mirror URL and read the log successfully. No project source was affected. |
| First CUDA completion target build | Link failed with undefined references to `SerialDispatcher` methods because the new completion library did not link `rtmlir_runtime`. | Added the missing CMake link dependency; subsequent build and CTest passed. |
| First scheduler experiment build | `SliceOrdinal` was unqualified in the runner; compilation failed. The source file also reached 316 physical lines. | Qualified the type and split the experiment CLI from its trial implementation; source stayed below the 250 pure-LOC review limit. Rebuilt successfully. |
| First scheduler trace design | A 75 µs HP release offset did not reliably make HP ready before the unsliced LP completed after warm-up. The first pilot did not record intended release time and is not included as a formal result. | Reduced the fixed release offset to 20 µs, added warm-up and alternating policy order, and recorded release, admission, dispatch, completion, and stream-span timestamps separately. Final raw data is in CSV. |
| Nsight Systems | `nsys profile` exited before profiling: installed 2025.6.3 “hasn't been installed with CUDA Toolkit 13.2.” | Recorded incompatibility and produced no profiler result. Did not install/change host tools. |
| Static analysis tooling | `clangd` is not installed and prior installation was declined; Markdown LSP is not configured. | Used build, CTest, direct executable QA, and file/source review. LSP results remain unavailable. |
| Planning review | Metis consultant attempts timed out; no review receipt/approval was produced. | No Metis approval is claimed. The roadmap remains a draft. |

## Negative and inconclusive experiment results

- In the final three-pair trace, one pair had slightly worse HP response with 16 slices (56 µs vs 54 µs). Preserve this; do not select only favorable repetitions.
- Across the three pairs, median GPU stream span grew from 0.121568 ms unsliced to 0.547904 ms sliced (~4.51×). The measured span includes inter-kernel idle gaps, but clearly records a cost in this setup.
- Three repetitions on one matrix pair are not enough to establish a stable response-time reduction. The measured median is descriptive only.
- Nsight timeline evidence is absent. The tool mismatch means launch order and GPU activity were not independently visualized.
- AISA utilization/latency/power/thermal impact was not measured. User clarified no inference/simulation was active, but no non-interference claim is made.

## Historical documents that predate later evidence

These files are retained as contemporaneous records. Their older “not run” status is not the current status for later-tested fixtures:

- `reports/ai_review_brief.md` — 2026-12-03 read-only review brief.
- `reports/next_actions_after_review.md` — early M1 review state; later additions document the GPU correctness/completion work.
- `reports/m1_kernel_implementation.md` — historical compile snapshot with a later supersession note.
- `reports/m1_cuda_completion_adapter_2026-12-07.md` — host-only stage; a later report records device event use.
- `reports/m1_gpu_correctness_2026-12-07.md` — first bounded GPU run, before sanitizer and scheduler experiment.
- `log.md` — remote copy read at 2026-12-07 still contained 2026-12-03 notes. It was not edited; use dated reports and this dossier for later evidence.

## Open engineering/research questions

1. Why is Nsight Systems 2025.6.3 incompatible with the mounted CUDA 13.2 toolkit on this Jetson container, and can an already-supported tool pairing collect the timeline without changing system packages?
2. How do HP response distributions and LP throughput behave over a broader shape, slice-count, and release-offset matrix with enough repetitions to estimate uncertainty?
3. Can a CUDA priority-stream baseline change queued work ordering on this device, and how does it compare with host completion-boundary dispatch? It must not be described as preemption.
4. What is the AISA workload’s actual response/utilization impact during test windows, and how can it be monitored without altering or stopping it?
5. How should the provisional FP32 tolerance handle cancellation and large magnitude ranges?
6. Which pinned LLVM/MLIR/NVVM revision can legally transform the GEMM and emit an executable Orin binary under CUDA 13.2?
7. Are the proposed K4/DATS and later SA-LLF/QAPS/SHMP designs distinguishable from prior work and useful under real measured workloads? No novelty is established.
8. What are the verified CAPI license/support and SPE/IVC recovery constraints for later integrations?
