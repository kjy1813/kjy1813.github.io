# RT-MLIR Independent Review Brief

> **Historical snapshot notice:** This read-only review brief predates the 2026-12-07 GPU correctness, sanitizer, and completion-boundary experiment. Those later results and their limitations are in `reports/m1_gpu_completion_and_correctness_2026-12-07.md` and `reports/m1_scheduler_experiment_2026-12-07.md`. The findings here remain useful as review context, not as current execution status.

**Prepared:** 2026-12-03 12:41 KST  
**Unified session worktree:** `/home/junyeong/sig_project/`  
**Review mode:** Read-only static review. Do not edit files, run `rtmlir_cuda_correctness --gpu`, launch a CUDA kernel, or benchmark; `aisa-vla-orin` is active.

Before reviewing, read the latest GitHub website mirror `SIG_compiler_project/log.md` for collaborator findings. Do not modify that log.

## Project status

- Target: Jetson AGX Orin Developer Kit, L4T 39.2.1, Ubuntu 24.04.4, CUDA Toolkit 13.2.86.
- Public NVIDIA NGC had no R39.2.1 L4T base image. The local dev image is Ubuntu 24.04 ARM64 with a read-only host CUDA Toolkit mount; GPU device nodes and `libcuda.so.1` are visible, but runtime compatibility is not proven.
- M0 environment/feasibility documents are under `reports/` and `docs/`.
- M1 K0–K3 CUDA kernels and launch checks exist under `kernels/`; `sm_87` compile succeeds. Host-only contract CTest passes 1/1.
- The GPU correctness executable requires explicit `--gpu`. No CUDA device query, GPU kernel execution, numerical GPU correctness test, Nsight trace, sanitizer run, or performance measurement has been performed.
- M1 is incomplete. No C++ scheduler/runtime or MLIR pass has been implemented. Review the files from this snapshot in the unified worktree; the website repository folder is only a separate mirror. `log.md` records progress but is not a substitute for the source files.

## Questions for review

1. **Kernel correctness:** Inspect `kernels/reference/*.cu` and `kernels/include/rtmlir/kernels.cuh` for indexing, overflow, bounds, tail handling, synchronization, and row-major layout defects. Verify K2 shared-memory barriers and K3's full-K/disjoint-row contract.
2. **Slice coverage:** Inspect the host partition formula in `kernels/tests/cuda_correctness.cpp`. Does it cover `[0,M)` exactly once for counts 1/2/4/8/16, including the M=17 one-row/tail case? Identify boundary cases still missing from the host tests.
3. **Validation/API contract:** Review `kernels/reference/contracts.cpp` and `kernels/tests/host_contracts.cpp` for invalid dimensions, null pointers, negative/empty row ranges, and any host validation that should occur before a CUDA call.
4. **Numerical tests:** Assess the CPU reference and provisional threshold `8 * FLT_EPSILON * K * (1 + |reference|)` in `kernels/tests/test_support.hpp`. Is its absolute/relative error handling defensible, especially near zero? Recommend evidence-based alternatives, but do not claim it is validated without GPU results.
5. **Build/container compatibility:** Review `CMakeLists.txt`, `containers/Dockerfile`, and `containers/compose.yaml`. Distinguish what compile evidence proves (`sm_87` cubin generation) from what remains unverified (device query, driver/runtime launch, exact R39.2.1 compatibility). Flag host-bind and reproducibility risks.
6. **M1 scope and scheduling:** Compare implemented work with `docs/M1_plan.md` and the specification. Identify missing baselines, event/CPU timing, scheduler boundaries, request traces, and fairness/throughput measurements. Do not describe a scheduler as implemented.
7. **Novelty risk:** Review `docs/related_work_matrix.md` and `docs/novelty_risk.md`, especially RTSS 2025 chunk-boundary scheduling, Orion, REEF, Quilt, RTInfer, and DySM. Separate confirmed mechanisms from hypotheses and identify the strongest missing comparison.

## Requested response

- Lead with concrete findings, ordered by severity.
- Give exact file paths and line numbers, explain the failure mechanism, and suggest the smallest corrective action.
- Separate verified issues from risks/questions. Do not edit the archive or imply any GPU test was run.
- If no defect is found, list the highest-risk unverified assumptions and the exact safe GPU evidence needed next.
