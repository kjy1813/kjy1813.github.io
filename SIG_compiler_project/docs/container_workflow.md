# Project Development Container

## Why this base

The Jetson host is Ubuntu 24.04 / L4T 39.2.1 with CUDA 13.2. NVIDIA's public NGC catalog and registry did not provide an `l4t-base` or `l4t-cuda` image tagged for R39.2.1; the public L4T base catalog reports R36.2.0 as latest, and its CUDA catalog reports CUDA 12.6.11 runtime. Using those older platform images would not match this host.

The project image therefore uses the immutable Ubuntu 24.04 ARM64 image digest `sha256:0441d7a15b4d567b3e581c598cea45bd2f38cb2834c3b706550c8bebf075064f`, pins its direct apt package versions, and bind-mounts the host's `/usr/local/cuda-13.2` read-only. The NVIDIA container runtime supplies the host-side Jetson platform libraries/device nodes. This is intentionally host-specific: it is not a portable CUDA image and does not isolate GPU use. LLVM/MLIR is deferred until its revision and NVVM compatibility are selected.

## Build and start

Run these commands from `/home/junyeong/sig_project/`.

BuildKit resource limits cap the build at one CPU quota and 4 GiB memory. Building the image does not run a GPU workload.

```bash
docker buildx build \
  --platform linux/arm64 \
  --resource cpu-quota=100000 \
  --resource memory=4g \
  --load \
  --file containers/Dockerfile \
  --tag rt-mlir-dev:ubuntu24.04-cuda13.2 \
  .

USER_ID="$(id -u)" GROUP_ID="$(id -g)" \
  docker compose --project-name containers --file containers/compose.yaml up --detach
```

The image was built on 2026-12-03 as `rt-mlir-dev:ubuntu24.04-cuda13.2` (local image ID `sha256:e88c84d6f862afa0db396908e1b0220c239dd07af62c2107814dccdc2e11eadc`, 208 MB). The service has a 2-CPU / 12-GiB memory limit with no additional swap, uses the NVIDIA runtime without privileged mode, mounts the repository at `/workspace`, and mounts CUDA read-only. It stays idle until a command is run inside it.

## Verify / enter / stop

```bash
docker compose --project-name containers --file containers/compose.yaml exec dev cmake --version
docker compose --project-name containers --file containers/compose.yaml exec dev ninja --version
docker compose --project-name containers --file containers/compose.yaml exec dev /usr/local/cuda-13.2/bin/nvcc --version
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /usr/local/cuda-13.2/bin/nvcc --gpu-architecture=sm_87 --compile \
  containers/cuda_compile_smoke.cu --output-file /tmp/rt-mlir-cuda-smoke.o
docker compose --project-name containers --file containers/compose.yaml exec dev \
  /usr/local/cuda-13.2/bin/cuobjdump --list-elf /tmp/rt-mlir-cuda-smoke.o
docker compose --project-name containers --file containers/compose.yaml exec dev bash
docker compose --project-name containers --file containers/compose.yaml stop
```

## M1 CUDA build and host-only checks

> **2026-12-07 update:** The later bounded GPU runtime/correctness and sanitizer results are recorded in `reports/m1_gpu_completion_and_correctness_2026-12-07.md` and `reports/m1_scheduler_experiment_2026-12-07.md`. They do not change the host-specific CUDA mount caveat or establish portability. Nsight Systems 2025.6.3 refused the CUDA 13.2 pairing.

> **2026-12-07 later update:** The 20-repetition scheduler matrix is documented in `reports/m1_scheduler_followup_20rep_2026-12-07.md`. A one-case CUDA activity timeline was later collected with the JetPack 7.2.1/L4T 39.2.1 Nsight Systems 2026.3.1 CLI extracted into `/tmp`; the host package set and the running AISA container were not changed. See `reports/m1_completion_boundary_trace_2026-12-07.md`. This profiler trace is bounded evidence, not a general timing profile or AISA impact measurement.

From the project directory inside the container:

```bash
cmake -S . -B /tmp/rt-mlir-m1-build -G Ninja -DCMAKE_CUDA_ARCHITECTURES=87
cmake --build /tmp/rt-mlir-m1-build --parallel 1
ctest --test-dir /tmp/rt-mlir-m1-build --output-on-failure
/tmp/rt-mlir-m1-build/rtmlir_cuda_correctness --help
```

The default CTest target is host-only input-contract validation. The CUDA correctness executable launches kernels only with `--gpu`; run that option only in an approved, non-conflicting GPU test window. The first M1 build used CUDA 13.2.86, GCC/G++ 13.3.0, CMake 3.28.3, Ninja 1.11.1, and compiled all K0–K3 translation units for `sm_87` without launching them.

The CUDA smoke command is a historical compile-only check: it verifies the mounted toolkit can emit an `sm_87` object but does not launch a GPU kernel. Later bounded CUDA correctness and scheduler runs are recorded in the dated reports. Do not run a GPU kernel or benchmark without a user-authorized safe window and a live check of the other containers; the GPU remains shared.

## Limits and future work

- The image is not derived from a matching NVIDIA L4T R39.2.1 rootfs, because no public matching tag was found. Device and driver-library visibility plus compile-only CUDA were tested; actual CUDA runtime kernel execution must be tested on a safe window before experiments.
- Host CUDA is a read-only bind mount, so the image alone is insufficient to reproduce this environment elsewhere. Record host L4T/driver/CUDA versions with every experiment.
- The Ubuntu package versions are pinned in the Dockerfile, but the Ubuntu apt repository snapshot is not frozen; the resulting local image digest is the exact built artifact.
- Add a pinned LLVM/MLIR build layer only after the M0 compatibility decision. Do not install LLVM/MLIR on the host.
- Never start the project container with `--privileged`, `--network host`, system package changes, or GPU benchmark commands unless separately justified and approved.
