# M1 GPU correctness: initial small-shape run

**Recorded:** 2026-12-07 04:49 KST. The user explicitly confirmed proceeding with the short device-access and correctness test; this is not permission for sanitizer, profiling, or benchmarks.

## Environment and scope

- Host: aarch64, Linux `6.8.12-1021-tegra`.
- Existing project container: `rt-mlir-dev:ubuntu24.04-cuda13.2`, image ID `sha256:e88c84d6f862afa0db396908e1b0220c239dd07af62c2107814dccdc2e11eadc`.
- CUDA compiler: 13.2.86; target `sm_87`. Build location: `/workspace/build/m1`, mapped to this project root.
- Correctness executable SHA-256: `d3ce5d98d8c8428ad7d29af33656d15318bba15829d8e1e6dd3feae92a424071`.
- `aisa-vla-orin` remained running; `esl.droid_compute_peer` appeared in `docker top` before and after. Process presence is not proof of workload non-interference, and GPU utilization or request latency was not monitored.

## Commands and observed results

The project container was configured and built using `cmake -S /workspace -B /workspace/build/m1 -G Ninja -DCMAKE_CUDA_ARCHITECTURES=87`, `cmake --build /workspace/build/m1 --parallel 1`, and `ctest --test-dir /workspace/build/m1 --output-on-failure`. Build succeeded and host CTest passed 2/2.

Then `docker compose --project-name containers --file containers/compose.yaml exec -T dev /workspace/build/m1/rtmlir_cuda_correctness --gpu` returned status 0. The executable calls `cudaGetDeviceCount`, runs K0 first, and synchronizes before checking results; it did not print the device name, compute capability, grid properties, or stream-priority range.

- K0 vector add: exact match.
- K1 naive and K2 tiled GEMM: all three encoded shapes `(37,29,23)`, `(17,13,7)`, `(5,7,3)` passed. Maximum reported absolute errors respectively were `2.38419e-07`, `1.78814e-07`, and `5.96046e-08` for each kernel.
- K3 naive row slicing and tiled row slicing: shape `(17,13,7)` passed for slice counts 1, 2, 4, 8, and 16; each reported max absolute error `1.78814e-07`.
- The reported normalized-error metric uses a denominator floor; the test tolerance is provisional. Passing these particular fixtures does not establish accuracy for all inputs.

## Evidence boundary

This demonstrates CUDA runtime access and actual execution/correctness for the encoded small fixtures on this run, not a complete M1 gate. Actual device properties were not printed. No Compute Sanitizer, Nsight, performance benchmark, scheduling experiment, or latency/throughput measurement was run. No claim of interference-free operation, memory/race safety, hard real-time behavior, or performance improvement follows from this result.
