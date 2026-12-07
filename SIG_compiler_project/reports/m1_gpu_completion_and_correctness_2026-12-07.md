# M1 GPU completion and correctness check

**Run time:** 2026-12-07 05:18 KST. The user explicitly authorized proceeding while `aisa-vla-orin` was active. This was a short correctness check, not a benchmark.

## Live workload context

Before launch, `docker ps` showed `aisa-vla-orin Up 13 days` and the project container `rt-mlir-dev Up 3 days`. Both GPU test programs ran sequentially in the existing project container. No container was stopped or modified. GPU utilization, AISA request latency, and workload interference were not monitored; therefore non-interference is unknown.

## Device/runtime properties observed

The completion harness queried device 0 and printed:

- Device name: `Orin`
- Compute capability: 8.7
- Multiprocessors: 16
- Maximum grid: X=`2147483647`, Y=`65535`, Z=`65535`
- CUDA Runtime version encoding: `13020` (CUDA 13.2)

Driver version and stream-priority range were not queried.

## CUDA completion path

`rtmlir_cuda_completion_gpu_tests --gpu` returned status 0. It allocated device buffers, submitted one K0 vector-add operation to the default stream, recorded the timing-disabled CUDA event after launch, synchronized the device for this correctness check, queried the event as complete, and passed the observed completion state/token to `complete_dispatch_if_ready()`. The dispatcher reached its drained state, and the copied vector result exactly matched the host expectation.

The harness also confirmed that an unrecorded event does not advance the dispatcher. Pending and stale/error transitions remain covered by the GPU-free `cuda_completion_tests`.

## Existing kernel correctness run

`rtmlir_cuda_correctness --gpu` returned status 0 in the same session:

- K0 vector add: exact output match.
- K1 naive and K2 tiled GEMM: all three encoded shapes `(37,29,23)`, `(17,13,7)`, `(5,7,3)` passed. Reported maximum absolute errors were `2.38419e-07`, `1.78814e-07`, and `5.96046e-08`, respectively, for both kernels.
- K3 naive row-sliced and K2 tiled row-sliced GEMM: `(17,13,7)` passed at slice counts 1/2/4/8/16; each reported maximum absolute error `1.78814e-07`.

The correctness tolerance remains provisional and these fixtures do not establish correctness over all inputs.

## Evidence boundary

This run establishes device/runtime access and the tested numerical cases on this particular run. The completion harness uses `cudaDeviceSynchronize()` before querying the event, so it does not establish non-blocking polling behavior or a real HP/LP scheduling benefit. No AISA interference measurement, Compute Sanitizer, Nsight, benchmark, CPU/CUDA timing, stream-priority query, or scheduler workload experiment was performed. No WCET, hard real-time, memory-safety, or performance-improvement claim follows.

Next: validate non-blocking event polling and the error path, then run Compute Sanitizer and a controlled HP/LP timeline experiment. Repeat only with the user's authorization for concurrent GPU use or a coordinated safe window; record AISA-side impact if it is to be claimed.
