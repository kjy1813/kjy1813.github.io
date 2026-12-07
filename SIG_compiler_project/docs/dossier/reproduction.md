# Reproduction Guide

This guide distinguishes checks that can be run without launching GPU work from explicit GPU checks. The project container is host-specific: Ubuntu 24.04 ARM64 with a read-only mount of `/usr/local/cuda-13.2`. It is not a portable CUDA runtime image and requires compatible NVIDIA device/driver exposure for GPU commands.

## Source and artifact requirements

- Full source and dated artifacts are stored in this project tree; build binaries are generated locally and are not source evidence.
- Tested host/toolchain snapshot: Jetson AGX Orin Developer Kit, aarch64, L4T 39.2.1, Ubuntu 24.04.4, Linux `6.8.12-1021-tegra`, CUDA Toolkit/Runtime 13.2.86, GCC/G++ 13.3.0, CMake 3.28.3, Ninja 1.11.1, `sm_87`.
- Exact Orin module SKU/P-number and GPU driver version used by the dated tests were not recorded. Do not infer them.
- Container image source/digest and limitations are recorded in `containers/Dockerfile`, `containers/compose.yaml`, `docs/container_workflow.md`, and `DEPENDENCIES.md`. CUDA is bind-mounted from the host; the image alone cannot reproduce execution on a machine without a compatible device stack.

## GPU-free build and tests

Run at the canonical source root with the existing project dev container:

```bash
docker compose --project-name containers --file containers/compose.yaml exec dev \
  cmake -S /workspace -B /workspace/build/m1 -G Ninja \
  -DCMAKE_CUDA_ARCHITECTURES=87
docker compose --project-name containers --file containers/compose.yaml exec dev \
  cmake --build /workspace/build/m1 --parallel 1
docker compose --project-name containers --file containers/compose.yaml exec dev \
  ctest --test-dir /workspace/build/m1 --output-on-failure
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /workspace/build/m1/rtmlir_host_contracts
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /workspace/build/m1/rtmlir_scheduler_tests
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /workspace/build/m1/rtmlir_cuda_completion_tests
```

Expected recorded result: CTest 3/3 pass; all three direct host test executables print a pass message. The top-level CMake configure still requires NVCC because CUDA sources are part of the project, even though these tests do not launch GPU kernels.

CLI safe-path checks:

```bash
/workspace/build/m1/rtmlir_cuda_correctness --help
/workspace/build/m1/rtmlir_cuda_completion_gpu_tests --help
/workspace/build/m1/rtmlir_scheduler_gpu_experiment --help
```

Unknown flags print usage and return status 2 without launching kernels.

## GPU correctness and sanitizer

These commands launch kernels. Run only after confirming the current workload situation and obtaining user authorization or a coordinated safe test window. Do not stop or alter another container.

```bash
/workspace/build/m1/rtmlir_cuda_correctness --gpu
/workspace/build/m1/rtmlir_cuda_completion_gpu_tests --gpu
for tool in memcheck racecheck synccheck initcheck; do
  /usr/local/cuda-13.2/bin/compute-sanitizer \
    --error-exitcode 99 --tool "$tool" \
    /workspace/build/m1/rtmlir_cuda_correctness --gpu
```

The dated run passed the encoded fixture matrix listed in `evidence_ledger.md`. The completion correctness harness synchronizes before querying its event; it is not the asynchronous scheduler experiment.

The four-baseline scheduler runner was also run separately under all four Compute Sanitizer tools. Those instrumented runs passed correctness but their timing output is not performance evidence.

## Fixed-trace scheduler experiment

The runner defaults to the historical five-repetition pilot. The latest follow-up uses 20 measured repetitions per cell (2 LP shapes × 2 HP release offsets × 4 policies × 20 = 320 rows), plus one warm-up per policy/shape at the 20 µs release offset:

```bash
/workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu --repetitions 20
```

It compares FIFO unsliced, host fixed-priority unsliced, CUDA low/high-priority streams unsliced, and fixed-priority 16 output-row slices. The workload matrix is defined in the runner: LP shapes `(128,64,128)` / `(256,128,256)`, HP `(16,16,32)`, and HP releases 20/100 µs after LP submit. Outputs include raw host timestamps and a CUDA event span. The span includes idle gaps between launches; host-observed HP completion includes event-poll and scheduler delay. Sanitizer-instrumented timings must not be mixed with primary results.

The latest 320 clean rows are in `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv`; the exact runner stdout is preserved in `reports/m1_scheduler_matrix_followup_stdout_2026-12-07.log`. The stdout transcript contains two metadata lines and per-trial correctness messages before the CSV header and data; the clean CSV was extracted with DuckDB using `skip=658` and retains all 320 rows unchanged. Reproduce validation and summaries with `uv run reports/m1_scheduler_followup_analysis.py`. The follow-up report documents the pre-registered analysis and limits. Neither the 80-trial pilot nor the 320-trial matrix was run under Sanitizer; an earlier smaller four-baseline runner passed all four tools. Do not expect identical timings on another device or run. The 20-repetition summaries are exploratory, not stable p95/p99 or causal conclusions.

## Application-level completion trace

This captures host-observed event-query completion and dispatcher decisions for one fixed-sliced trial. It is a diagnostic trace, not a performance run or independent GPU profiler timeline. The current recorded case is LP `(256,128,256)`, HP `(16,16,32)`, release delay 20 µs:

```bash
docker compose --project-name containers --file containers/compose.yaml exec --no-TTY dev \
  /workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu --trace-boundary \
  > reports/m1_completion_boundary_trace_stdout_2026-12-07.log \
  2> reports/m1_completion_boundary_trace_stderr_2026-12-07.log
```

The runner prints a metadata line then CSV event rows; validation output is on stderr. The clean 70-row trace is `reports/m1_completion_boundary_trace_raw_2026-12-07.csv`. It records host `steady_clock` offsets for CUDA event-query success, dispatcher completion, dispatch choice, and launch return. Do not interpret these as CUDA device timestamps or a substitute for Nsight/CUPTI profiling.

## Profiler state

The installed Nsight Systems 2025.6.3 refused the mounted CUDA 13.2 pairing. A matching JetPack 7.2.1/L4T 39.2.1 Nsight Systems 2026.3.1 ARM64 package was downloaded and extracted under `/tmp` (not installed), then its CLI ran inside the existing dev container:

```bash
/tmp/rtmlir-nsys-full/target-linux-sbsa-armv8/nsys profile \
  --trace=cuda --sample=none --cpuctxsw=none \
  --output=/workspace/reports/m1_completion_boundary_nsys_2026-12-07 \
  /workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu --trace-boundary
```

It produced `reports/m1_completion_boundary_nsys_2026-12-07.nsys-rep` and the GPU/API CSV summaries listed in `docs/dossier/file_map.md`. The bounded trace shows 16 LP tile-slice kernels with one HP tiled kernel between LP slices. Keep the original `.nsys-rep`; event-span numbers alone are not a profiler trace. The profile covers one diagnostic case, not a broad workload matrix. No host package or system configuration was changed.

## What can be learned without the target device

Readers can inspect all source, decisions, and dated evidence without the Jetson. Host logical replay and state tests do not require a physical GPU once C++/CUDA build dependencies are available. The existing container workflow relies on the target host's CUDA bind mount, so a machine without CUDA 13.2/NVIDIA device support cannot reproduce the CUDA build or GPU results using that container definition alone. Logical model ticks must never be presented as measured GPU times.
