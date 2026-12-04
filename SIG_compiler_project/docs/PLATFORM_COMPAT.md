# Platform Compatibility Ledger

## Observed target

- Device tree identifies `NVIDIA Jetson AGX Orin Developer Kit`.
- L4T reports R39 revision 2.1; installed core package is 39.2.1. OS is Ubuntu 24.04.4, kernel `6.8.12-1021-tegra`, architecture aarch64.
- CUDA 13.2.86 is installed outside the default shell PATH at `/usr/local/cuda-13.2`; `nvcc --list-gpu-arch` advertises `compute_87`.
- NVIDIA's Jetson Linux R39.2 Developer Guide says the guide covers R39.2 GA and includes Jetson AGX Orin. This is release-family evidence, not a patch-specific guarantee.

## Feature matrix

| Feature | Current result | Proof still required |
|---|---|---|
| CUDA toolkit/compiler | present | compile and run tiny CUDA program during safe GPU window |
| Orin compute capability | not queried at runtime | CUDA Runtime `cudaGetDeviceProperties`; do not substitute compiler target list |
| MLIR GPU/NVVM | absent locally | pin LLVM revision; build out-of-tree; verify actual lowering and runtime binary load |
| Nsight Systems | installed | prove trace collection on this driver/toolkit without unacceptable interference |
| RT Linux | unresolved | identify kernel config and matching R39.2 RT packages; documentation calls Orin support Developer Preview |
| SPE/IVC | unresolved | matching R39 documentation, installed SDK/channel state, emulator first |
| AUTOSAR Adaptive | unresolved | CAPI exact tag/API/license/support, or label vsomeip strictly as SOME/IP prototype |

## Authoritative platform references

1. NVIDIA Jetson Linux R39.2 Developer Guide (applies to R39.2 GA; Orin product family): https://docs.nvidia.com/jetson/archives/r39.2/DeveloperGuide/index.html
2. NVIDIA R39.2 Real-Time Kernel guide (lists AGX Orin support as Developer Preview; installation requires package and boot changes, not executed): https://docs.nvidia.com/jetson/archives/r39.2/DeveloperGuide/SD/Kernel/RealTimeKernel.html
3. NVIDIA CUDA 13.2 Programming Guide, stream priorities: https://docs.nvidia.com/cuda/archive/13.2.0/cuda-c-programming-guide/index.html

Current user-space GPU use is not treated as idle: `aisa-vla-orin` is running. No GPU workload, device query, profiler capture, package install, power-mode adjustment, or reboot was performed for this ledger.
