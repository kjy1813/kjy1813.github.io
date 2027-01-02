# Run RUN-20261218-075822-AGX-CUDA-RUNTIME-SMOKE

- Experiment/task/track: AGX-01 / CP-01 / COMMON, minimal CUDA runtime functional correctness.
- Platform/environment: Jetson AGX Orin / `ENV-20261218-075822-AGX-CUDA-TRT`; sanitized device identity.
- Evidence class: `MEASURED_GPU_FUNCTIONAL_CORRECTNESS`, not a benchmark.
- Base/source: `71fa73cdb71aa386cacc9cfc216a8ed3e4046c0e`; dirty because the exact uncommitted smoke source was under test.
- Source SHA-256: `f46c5f4fe608ca9f9338b712214c0c542a47ac4bcb657d06acf18dc0a16dff39`.
- Build artifact: `/tmp/opencode/cuda-runtime-smoke/cuda_runtime_smoke`; not stored in Git; SHA-256 `9a1f4c16c7c975ec31c3eec48973fc3806fcde2790a4e960ba5f86121b021265`.
- Toolchain/build: CUDA 13.2 NVCC V13.2.86; C++17; `-arch=sm_87 -O2`; compile exit 0.
- Functional acceptance: one actual kernel launch; 256 deterministic results must match a host reference, mismatch count must be zero, output checksum must equal the expected checksum, and every CUDA allocation/copy/launch/synchronization/free result must be checked.

## Observed result

The kernel invocation exited 0 with `elements=256`, `mismatches=0`, `output_sum=1408`, `weighted_sum=4375168`, and checksum `15914093750799126659`. This establishes functional execution and exact result correctness for this tiny kernel on this session's AGX CUDA runtime. It is not latency, throughput, sustained-load, thermal, or production-runtime evidence.

The original intentional `cudaMalloc` null-output-pointer path observed CUDA error code 1 (`invalid argument`) and exited 0 after confirming a non-success result. Oracle review found that the source did not require the exact error enum and that the second-allocation failure branch ignored a cleanup error. The corrected source requires exactly `cudaErrorInvalidValue`, propagates cleanup failure as exit 2, and was recompiled and rerun on the same AGX. The corrected kernel and exact-error paths exited 0 with unchanged result values; an unsupported CLI option exited 64. Original commands remain in `build-run.log`; post-review commands are in `review-fix-build-run.log`.

## TensorRT separation

Native runtime packages and shared libraries report TensorRT 10.16.2 (`10.16.2.10-1+cuda13.2`). No `NvInfer*.h`, native development package, or `trtexec` was found in the searched locations. No TensorRT source was compiled and no inference was attempted or claimed. Python binding availability is a separate concern and is not used to infer C++ runtime readiness.

## Documentation and limits

The CUDA calls were selected after checking their exact declarations in installed CUDA 13.2 headers. The external runtime memory reference consulted before this task was NVIDIA's current CUDA Runtime API memory documentation at <https://docs.nvidia.com/cuda/cuda-runtime-api/group__CUDART__MEMORY.html>; that page was version 13.5 while the installed toolkit and tested headers are 13.2, so the installed headers control this build and the version mismatch is explicit.

No install, persistent PATH, power mode, clocks, kernel, network, CAN, real vehicle, or benchmark was touched. No performance comparison was run. Temporary binaries are not published and can be rebuilt from the preserved source. `sha256sums.txt` contains only repository artifacts and succeeds without either observed binary; their hashes remain `LOCAL_ONLY` provenance in the manifest.
