# M1 completion-boundary trace investigation

**Investigation opened:** 2026-12-07 KST; exact opening minute not recorded.  
**Trace protocol recorded:** 2026-12-07 20:57 KST, before trace capture.  
**Status:** Host event trace and a bounded Nsight Systems GPU timeline captured; AISA impact remains unmeasured.  
**Published source baseline:** `main` at `3a08f405aa660c0b7d619f19b87d6b29351fc2e4`.

## User authorization and safety boundary

- The user stated `aisa-vla-orin` was idle and authorized GPU use.
- Live recheck showed `rt-mlir-dev` and `aisa-vla-orin` running; `docker top aisa-vla-orin` showed only `sleep infinity`.
- `nvpmodel -q` reported `MODE_50W`; this was read-only. No host packages, CUDA, drivers, power mode, containers, or AISA workload were changed or started.
- AISA service response/utilization/power/thermal effects remain unmeasured. An idle container is not an AISA interference measurement.

## Profiler/tool investigation

1. Installed Nsight Systems 2025.6.3 still exits with: `Nsight Systems 2025.6.3 hasn't been installed with CUDA Toolkit 13.2`. No report was collected with that version and no software was installed.
2. The [official CUPTI 13.2 Activity API](https://docs.nvidia.com/cupti/13.2.1/api/group__CUPTI__ACTIVITY__API.html) documents Runtime and kernel activity records, but the required development headers (including `cupti_activity.h`) are missing from the mounted CUDA 13.2 include locations and the usual CUPTI locations checked on this host/container. A shared library named `libcupti.so.2026.1.2` is present through the `/usr/local/cuda/targets/sbsa-linux/lib` symlink, but matching CUDA 13.2 headers are absent, so this host state is not sufficient to build a supported Activity API trace. `ncu --version` reports that Nsight Compute is not installed. No CUPTI package or host change will be attempted without approval.
3. Before finding a compatible profiler package, instrument the existing host scheduler path at its actual `cudaEventQuery` completion result, dispatcher completion transition, dispatch decision, and kernel-launch return. This application-level host-observed event trace remains distinct from profiler/device timestamps.
4. NVIDIA's official JetPack 7.2.1 / L4T 39.2.1 release lists Nsight Systems 2026.3. The matching official ARM64 package `nsight-systems-2026.3.1` (`2026.3.1.157-263138048394v0`) was downloaded with `apt-get download`, extracted under `/tmp`, and copied into the existing `rt-mlir-dev` container's `/tmp`. The `.deb` SHA-256 is `72640c2c40dca2f7f45aa79b06de4c51615ba008b8c4f32fb9807dae7d8f7ab2`; no package was installed and no host package files were changed. The packaged CLI's `--version` succeeded in the dev container. A first temporary copy flattened the target directory and failed with a package-layout error; copying the full version directory fixed the invocation. The temporary profiler remains outside project source.

## Predeclared trace case and acceptance checks

- One fixed-priority `fixed_sliced16` trial, LP `(256,128,256)`, HP `(16,16,32)`, HP release delay 20 µs, one in-flight LP slice at a time.
- Record event index, steady-clock-relative microseconds, event kind, request ID, and LP slice index. Capture the event-query completion and subsequent dispatcher-selection ordering.
- Each `cuda_event_query_complete` must be followed by the matching `dispatcher_completion_applied` token. The HP `dispatch_decision` must occur after HP admission and after an observed LP slice completion; it must precede final LP completion if the trace demonstrates the intended cooperative boundary.
- The one trace run must pass both LP and HP CPU-reference output checks. Treat its timings as a mechanism trace, not a response-distribution estimate.
- Keep the raw trace and complete stdout/stderr transcripts. The application-level timing trace is diagnostic only; the later Nsight profile of the same scenario is a separate profiled run and must not be mixed into the 320-row timing matrix.

## Results

- The bounded trace ran at 2026-12-07 20:58 KST and exited 0. It used one `fixed_sliced16` host-dispatch trial for LP `(256,128,256)`, HP `(16,16,32)`, and 20 µs HP release delay. This diagnostic trace had no trace-mode warm-up and is not a performance sample.
- Both LP and HP CPU-reference output checks passed. The trace has 70 events: 17 dispatch decisions, 17 launch-return events, 17 successful CUDA event-query completions, and 17 matching dispatcher-completion transitions. Host timestamps were monotonic.
- In the first LP slice boundary, HP was admitted at 411 µs; the LP slice 0 event query returned complete at 435 µs; dispatcher completion was applied at 438 µs; and the HP dispatch decision followed at 440 µs. The final LP slice completed at 1,744 µs. Thus, in this run, HP was selected after a completed LP kernel boundary while LP still had slices remaining. This confirms host-observed cooperative boundary behavior for one trace, not GPU in-flight preemption.
- The single-trial host-observed HP response was 304 µs. Do not compare this one-run trace value against the 320-row matrix as an estimate; the trace path adds per-event recording overhead.
- The same trace-mode application was profiled with the temporary Nsight Systems 2026.3.1 CLI using `nsys profile --trace=cuda --sample=none --cpuctxsw=none`. The `.nsys-rep` report is 44,085 bytes. Nsight's CUDA GPU trace lists 17 GEMM kernels: 16 `gemm_rows_tiled_kernel` LP slices and one `gemm_tiled_kernel` HP kernel. The first LP slice ran from 344244025 to 344298047 ns; HP ran from 344528856 to 344542329 ns; LP slice 1 began at 344577181 ns. Thus the GPU timeline shows the HP kernel between LP slices. The CUDA API summary records 17 successful `cudaLaunchKernel` calls and 300 successful `cudaEventQuery` calls.
- The corresponding CSV summaries are `reports/m1_completion_boundary_nsys_gpu_trace_cuda_gpu_trace.csv`, `reports/m1_completion_boundary_nsys_api_cuda_api_sum.csv`, and `reports/m1_completion_boundary_nsys_api_trace_cuda_api_trace.csv`. `nsys stats` correlated all 17 GEMM GPU activities with successful `cudaLaunchKernel` API records.
- Nsight `.nsys-rep` SHA-256: `968d69ae206f194576b06e029f5bf838b626ffd73fe889ec877a2ca89d849072`; `cuda_gpu_trace` CSV SHA-256: `e432bffdd29f7d1c6064376534938ab6bed222beebdb2454ef0cd94f9146a129`; `cuda_api_sum` CSV SHA-256: `14cc5ce79408a6cf6580f50c7a16490855cbabc8253538cdaf975f4010679ea7`.
- Full stdout event transcript: `reports/m1_completion_boundary_trace_stdout_2026-12-07.log`; validation stderr: `reports/m1_completion_boundary_trace_stderr_2026-12-07.log`; data-only CSV: `reports/m1_completion_boundary_trace_raw_2026-12-07.csv` (70 event rows). The clean CSV was extracted from stdout with DuckDB `read_csv(..., skip=1, header=true)`. Their SHA-256 hashes are `957eb87ab132cd8eb7cb08715a5b9c39935c211c82e74ce381dc7e61be70af85`, `cf0ef5b0a8cefdbc4c230bfb673ee18bda039cf3064b459c8df09aa005d30f3a`, and `728dd4d9fffb3520838d524332b5cbf427a6e9c3b449e273008348ca1801474c`, respectively.
- Source hashes: `scheduler_gpu_trial.hpp` `150855c4cc04282a0c6f3f030b1279e752b4309c7153019ff8d80ef4db8b8704`; `scheduler_gpu_trial.cpp` `904b90fd9b91a879399985d2c7f84cfb4a2d4a6508945c07f1e2703fbeb4bebd`; `scheduler_gpu_experiment.cpp` `bf07d267527ddc2e77af5ef360ab202c4a5cda1c7ec30f747f0f4d853d4f6f16`.
- Trace runner binary SHA-256: `d3c52226056c512332d1ddb1dff69500d887c9104f83710a52b85f1f23d8f8b0`.
- Those source files were subsequently published in `main` commits `443286a5378dac8b9c31f13f6d5662cdd370217e` and `4973c0dcf75712a51044764b1ff6b06eebfe0da4`; the published blob contents match the listed SHA-256 values.
- The 320-row timing matrix remains on the previous runner binary and was not repeated after enabling trace capture. The trace mode does not alter the default matrix path.

## Unresolved boundaries

The Nsight GPU timeline now independently shows the kernel sequence for this one fixed-slice scenario, while the host event trace shows the dispatch decision after event completion. This does not establish AISA non-interference, broad policy superiority, tail distributions, WCET, or hard-real-time behavior. Nsight 2025.6.3 remains incompatible; 2026.3.1 worked as a temporary extracted target CLI. CUPTI development headers remain absent. The bounded M1 scheduling reproduction gate is met for the tested fixtures and trace; AISA impact and broader generalization remain open.
