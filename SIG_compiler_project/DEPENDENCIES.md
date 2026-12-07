# Dependency and Platform Evidence

Snapshot date: 2026-12-03 (Jetson host). Statuses describe observation, not a compatibility guarantee.

| Component | Observed version/state | Evidence | Status / action |
|---|---|---|---|
| Board | Jetson AGX Orin Developer Kit; module SKU unknown | device-tree model | Confirm exact module P-number before SKU-specific claims |
| Jetson Linux | L4T 39.2.1 | `/etc/nv_tegra_release`, `nvidia-l4t-core` | NVIDIA R39.2 guide is nearest release documentation; patch-specific behavior still needs validation |
| Ubuntu / Kernel | Ubuntu 24.04.4; `6.8.12-1021-tegra` | os-release, uname | Observed |
| CUDA Toolkit | 13.2.86 (`cuda-toolkit-13-2` package 13.2.2) | dpkg, `/usr/local/cuda-13.2/bin/nvcc --version` | Installed; add no system PATH changes. Use explicit binary path in project-local scripts after re-check |
| CUDA target | compiler advertises `compute_87` | `nvcc --list-gpu-arch` | Target accepted by compiler; actual device capability not runtime-tested |
| CUDA Runtime | 13.2.86 | dpkg and shared library | Present; runtime execution unverified |
| cuBLAS | 13.4.1.3 | dpkg | Present; GEMM result/perf unverified |
| NVIDIA driver | Open kernel module `r595_00` | `/proc/driver/nvidia/version` | Observed; runtime compatibility not independently tested |
| LLVM / MLIR | tools/packages absent in expected paths | PATH and dpkg query | Not installed; choose pinned revision/build only after isolated feasibility check |
| Host CMake / Ninja / Clang | not found on host PATH | `command -v` | Project container supplies CMake 3.28.3, Ninja 1.11.1, GCC/G++ 13.3.0; LLVM/MLIR remains absent |
| Nsight Systems | 2025.6.3.541 | `nsys --version`; `nsys profile` attempted 2026-12-07 | Installed but refused CUDA 13.2 pairing (“hasn't been installed with CUDA Toolkit 13.2”); no trace produced |
| Nsight Compute | `ncu` binary under CUDA 13.2 `bin` | filesystem | Not on PATH; usage and device support unverified |
| Docker | 29.7.2 | `docker --version` | Installed; existing `aisa-vla-orin` container is active; do not alter it |
| Git | 2.43.0; `/home/junyeong/sig_project` initialized on `main`, no project commits | `git --version`, local worktree | This is the unified session worktree. The website repository is a separate mirror with its own unrelated local changes. |
| PREEMPT_RT | unknown | sysfs flag/config unavailable | NVIDIA R39.2 documentation calls Orin RT kernel Developer Preview; no kernel change without approval |
| AUTOSAR CAPI / vsomeip | unknown | not assessed | Optional after Core; verify exact source tag, license, build, and runtime |
| SPE FreeRTOS / IVC | unknown | not assessed | Optional after Core; no DT/firmware changes without approval |
| Project development image | `rt-mlir-dev:ubuntu24.04-cuda13.2`, image ID `sha256:e88c84d6f862afa0db396908e1b0220c239dd07af62c2107814dccdc2e11eadc` (208 MB) | Docker image inspect; build on 2026-12-03 from `containers/Dockerfile` | Ubuntu 24.04 arm64; direct apt versions pinned; CUDA host bind mount at runtime; LLVM/MLIR deferred |
| NVIDIA container runtime | 1.19.1; project container is running with runtime `nvidia` | `nvidia-container-runtime --version`, `docker inspect rt-mlir-dev` | `/dev/nvhost-gpu`, `/dev/nvidia0`, and `libcuda.so.1` visible; `nvcc` 13.2.86 works. Bounded CUDA runtime/kernel correctness and event/scheduler tests ran 2026-12-07; details and limits are in dated reports. |

Do not infer that the latest upstream versions are compatible with this exact R39.2.1 + CUDA 13.2 environment. Record chosen source URLs, revisions, license, build flags, and tested features here before dependency adoption.
