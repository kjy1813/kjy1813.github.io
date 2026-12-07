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

- In the earlier two-policy pilot, one pair had slightly worse HP response with 16 slices (56 µs vs 54 µs); that pilot remains separately preserved.
- In the four-baseline follow-up, median stream span was 0.881888 ms for 16 slices versus 0.161344 ms for CUDA priority streams (~5.47×). Serial spans include inter-kernel idle gaps.
- Three repetitions on one matrix pair are not enough to establish stable response distributions. Medians are descriptive only; AISA-side impact is also unmeasured.
- The initial matrix covered two LP shapes, two release offsets, and five repetitions per cell. A later pre-registered follow-up retained the same matrix and increased to 20 repetitions per cell (320 rows). For the smaller `(128,64,128)` LP at 100 µs, the follow-up again showed that slicing extended LP lifetime without improving median HP response (28 µs sliced vs 27.5 µs FIFO; 20/20 vs 0/20 HP-before-LP). This remains a negative case for over-slicing, not a policy win.
- In the larger `(256,128,256)` case, the 20-repetition follow-up found median HP response of 55.5 µs sliced vs 143 µs FIFO at 20 µs release; CUDA priority was 67 µs. Slicing had about 4.54× FIFO median stream span. At 100 µs, CUDA priority had mixed ordering (HP-before-LP in 14/20 trials). Preserve both matrix CSVs and avoid causal/general claims.
- Nsight Systems 2025.6.3 refused the CUDA 13.2 Toolkit pairing. A matching JetPack 7.2.1/L4T 39.2.1 Nsight Systems 2026.3.1 package was extracted under `/tmp` and successfully captured one `.nsys-rep` CUDA timeline without installing packages. The timeline and host event trace are bounded to one fixed-sliced scenario; no broad profile matrix exists.
- A direct CUPTI Activity trace was investigated as a no-install alternative. CUDA 13.2 documentation describes the needed API, but the mounted toolchain lacks CUPTI development headers; the available `libcupti.so.2026.1.2` does not come with matching headers, and `ncu` is not installed. No CUPTI package was installed. A host event trace was added as a fallback; it complements but does not replace the later bounded Nsight Systems 2026.3.1 profile.
- The first published scheduler experiment contained only host-priority unsliced and fixed slicing. The follow-up added FIFO and CUDA priority streams; both CSVs are retained rather than overwriting the earlier pilot.
- During the four-baseline refactor, the first build of the new priority-stream source omitted the CUDA completion header and failed with unresolved runtime types. Adding the include fixed compilation; the CTest suite remained green.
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

1. Can the isolated Nsight Systems 2026.3.1 CLI remain available for repeated profiling without changing host packages, and can the trace matrix be expanded beyond the single fixed-sliced scenario? The current profile is genuine CUDA activity evidence but does not provide broad coverage.
2. How do HP response distributions and LP throughput behave over a broader shape, slice-count, and release-offset matrix with enough repetitions to estimate uncertainty?
3. How stable is the observed CUDA priority-stream ordering across more than two LP shapes, two release offsets, and 20 repetitions? The current comparison remains a small matrix and must not be described as preemption.
4. What is the AISA workload’s actual response/utilization impact during test windows, and how can it be monitored without altering or stopping it?
5. How should the provisional FP32 tolerance handle cancellation and large magnitude ranges?
6. Which pinned LLVM/MLIR/NVVM revision can legally transform the GEMM and emit an executable Orin binary under CUDA 13.2?
7. Are the proposed K4/DATS and later SA-LLF/QAPS/SHMP designs distinguishable from prior work and useful under real measured workloads? No novelty is established.
8. What are the verified CAPI license/support and SPE/IVC recovery constraints for later integrations?
