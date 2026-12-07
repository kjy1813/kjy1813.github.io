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

This runs the recorded four-baseline matrix (2 LP shapes × 2 HP release offsets × 5 measured repetitions × 4 policies = 80 rows), plus one warm-up per policy/shape at the 20 µs release offset:

```bash
/workspace/build/m1/rtmlir_scheduler_gpu_experiment --gpu
```

It compares FIFO unsliced, host fixed-priority unsliced, CUDA low/high-priority streams unsliced, and fixed-priority 16 output-row slices. The workload matrix is defined in the runner: LP shapes `(128,64,128)` / `(256,128,256)`, HP `(16,16,32)`, and HP releases 20/100 µs after LP submit. Outputs include raw host timestamps and a CUDA event span. The span includes idle gaps between launches; host-observed HP completion includes event-poll and scheduler delay. Sanitizer-instrumented timings must not be mixed with primary results.

The latest 80 rows are in `reports/m1_scheduler_matrix_raw_2026-12-07.csv`; `reports/m1_scheduler_matrix_experiment_2026-12-07.md` summarizes medians and HP-before-LP counts and gives evidence limits. The 80-trial matrix itself was not run under Sanitizer so its timing rows are uninstrumented; an earlier single-shape four-baseline run passed all four tools. The two-policy pilot remains separately archived. Do not expect identical timings on another device or run. No fixed performance threshold or confidence interval is established.

## Profiler state

Nsight Systems was installed in the tested container but refused the CUDA 13.2 pairing. No `.nsys-rep` timeline was collected. Do not substitute event-span timing for a timeline or silently upgrade/install tools on the host. Resolve a supported tool pairing in an isolated environment.

## What can be learned without the target device

Readers can inspect all source, decisions, and dated evidence without the Jetson. Host logical replay and state tests do not require a physical GPU once C++/CUDA build dependencies are available. The existing container workflow relies on the target host's CUDA bind mount, so a machine without CUDA 13.2/NVIDIA device support cannot reproduce the CUDA build or GPU results using that container definition alone. Logical model ticks must never be presented as measured GPU times.
