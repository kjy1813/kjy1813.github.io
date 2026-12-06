# M1 CUDA completion adapter: host-verified preparation

**Recorded:** 2026-12-07 KST. CUDA event initialization, recording, and device polling were not run because the `aisa-vla-orin` workload is active and no safe non-conflicting window was established.

> **Later update:** The user subsequently confirmed no inference or simulation was active and authorized GPU work. The event path has since been exercised and a short HP/LP boundary experiment has run; see `reports/m1_gpu_completion_and_correctness_2026-12-07.md` and `reports/m1_scheduler_experiment_2026-12-07.md` for newer evidence.

## Collaborator guidance reviewed

The latest GitHub Pages `SIG_compiler_project/log.md` still identifies completion-boundary scheduling, CUDA timing, and GPU evidence as M1 blockers. The project specification likewise requires real completion observation before dispatching the next slice. This change prepares that path but does not claim to demonstrate hardware scheduling.

## Implementation

- Added `CudaCompletionEvent`, an RAII wrapper for a timing-disabled CUDA event with explicit initialize, stream record, and non-blocking query operations.
- Query results distinguish unrecorded, pending (`cudaErrorNotReady`), complete, and failed states while preserving asynchronous CUDA errors.
- `complete_dispatch_if_ready()` advances a `SerialDispatcher` only after successful event completion. A CUDA failure retires the matching in-flight request via `SerialDispatcher::fail()` rather than falsely marking it complete. Pending and unrecorded states leave it in flight.
- Added a separate `rtmlir_cuda_completion` target to keep the existing logical scheduler library independent from CUDA. Host tests cover status classification, uninitialized use, dispatcher transitions, and rejection of a stale CUDA failure token without disturbing the active request.

The eventual call order is: initialize the event; submit one kernel; after successful launch, record the event on that kernel's stream; query without blocking; and pass the query result with the same dispatch token to `complete_dispatch_if_ready()`. The caller must treat a failed CUDA status as an error and decide whether the CUDA context/runtime should be abandoned. The wrapper is not thread-safe and assumes the single-dispatcher ownership model.

## Verification

- Reconfigured and built `/workspace/build/m1` in the existing project container using CUDA Toolkit 13.2.86 and `sm_87` compile settings. No GPU device was queried.
- CTest passed 3/3: `host_contracts`, `scheduler_tests`, and `cuda_completion_tests`.
- Direct execution of completion and scheduler host tests passed.
- The first link attempt exposed that the new target did not link `rtmlir_runtime`; CMake linkage was corrected, then the complete build and tests passed.
- LSP diagnostics were unavailable: `clangd` is not installed and was previously declined.

## Not verified / next step

Host tests validate classification and dispatcher transitions, not CUDA event behavior. The wrapper was compiled but not initialized, recorded, or queried against a live CUDA stream. It is not yet driven by an end-to-end runner and does not provide CPU monotonic timing, CUDA event elapsed-time measurements, Nsight evidence, or real HP/LP response data. At a safe GPU window, test one launch -> event record -> repeated nonblocking query -> completion dispatch, then test the asynchronous-error path and sanitizer before running a scheduler experiment.
