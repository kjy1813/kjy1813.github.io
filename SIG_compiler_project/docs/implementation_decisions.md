# Implementation Decisions (M0)

This ledger records current choices and open questions. Update with evidence as milestones progress.

| ID | Decision | Rationale / evidence | Status |
|---|---|---|---|
| D001 | Preserve `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` as the canonical specification; do not make a second drifting copy yet. | It is already in the project root and claims single-source-of-truth status (§0). | Accepted |
| D002 | Execute M0 before source implementation; keep this milestone documentation-only. | Specification §0/§19/§22 mandates environment and feasibility first. | Accepted |
| D003 | No system/package/boot/kernel/power/SPE change or GPU benchmark during this pass. | Spec §0 and §18; existing `aisa-vla-orin` container active. | Accepted |
| D004 | `compute_87` support from `nvcc --list-gpu-arch` is not evidence of runtime device capability or successful kernel execution. | Compiler target list inspected; runtime query deliberately deferred to avoid interfering with current GPU research. | Accepted |
| D005 | Use explicit CUDA path `/usr/local/cuda-13.2/bin/nvcc` in any local smoke tooling; do not alter global PATH. | `nvcc` executes by full path but is not found on PATH. Re-check before use. | Accepted, revalidate |
| D006 | Defer LLVM/MLIR revision and build method selection until an isolated build feasibility test. | MLIR tools, CMake and Ninja are not installed in expected paths; no source build has been tested. | Open |
| D007 | Treat the RTSS 2025 TensorRT chunk scheduler as the closest initial baseline and largest novelty risk. | Primary-hosted full paper describes sequential chunks, one pending/executing engine, and boundary-level limited preemption. | Accepted, full comparison open |
| D008 | Do not claim AUTOSAR compliance, hard real-time, WCET, GPU preemption, or performance gains without corresponding implementation/test evidence. | Explicit specification constraints and CUDA stream-priority documentation. | Accepted |
| D009 | Use `/home/junyeong/sig_project/` as the unified session worktree; treat the website repository folder as a separate publication mirror. | User designated `sig_project` for all files produced in this session. | Accepted; this worktree has no project commits |
| D010 | Use a dedicated Ubuntu 24.04 ARM64 development image with read-only host CUDA 13.2 mount, rather than an older L4T image. | No public NVIDIA L4T base/CUDA image matching host R39.2.1 was found; R36/CUDA 12.6 images are mismatched. Image runs with NVIDIA runtime; `sm_87` compile-only smoke passes. | Accepted; runtime kernel test pending |
| D011 | Defer LLVM/MLIR installation in the container until a pinned revision and NVVM lowering path are selected. | Current host has no LLVM/MLIR tools; selecting a package version now would be speculative. | Open |
| D012 | Limit image build to one CPU quota/4 GiB and idle container to 2 CPUs/12 GiB RAM with no swap. | Existing research container remains active; bounded resources reduce host contention. | Accepted |

## Evidence update — 2026-12-07

The user explicitly authorized short GPU work after confirming `aisa-vla-orin` was not running inference or simulation. Device 0 reported Orin CC 8.7, 16 SMs, max grid `2147483647 x 65535 x 65535`, CUDA Runtime 13.2, and stream priorities greatest `-5` / least `0`. Encoded K0–K3 fixtures passed; Compute Sanitizer memcheck/racecheck/synccheck/initcheck passed for the encoded correctness harness. A three-pair HP/LP fixed-priority unsliced-versus-16-slice exploratory trial ran. Its trade-off and limitations are documented in `reports/m1_scheduler_experiment_2026-12-07.md`. Nsight Systems 2025.6.3 refused the CUDA 13.2 pairing; AISA impact was not monitored. M1 remains incomplete.

## Next decision gate

Resolve a supported Nsight/CUDA pairing without host changes, collect a kernel/dispatch timeline, and run a broader predeclared workload/repetition matrix with uncertainty and impact monitoring. Before M2, select a pinned LLVM/MLIR revision and document isolated-build, license, and CUDA/NVVM compatibility evidence.

Project progress is stored under the `sig_project` root. Read `log.md` at the start of future work; append a timestamped entry only when the user explicitly asks.
