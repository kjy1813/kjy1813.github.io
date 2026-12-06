# Platform Compatibility Ledger

## Observed target

- Device tree identifies `NVIDIA Jetson AGX Orin Developer Kit`.
- L4T reports R39 revision 2.1; installed core package is 39.2.1. OS is Ubuntu 24.04.4, kernel `6.8.12-1021-tegra`, architecture aarch64.
- CUDA 13.2.86 is installed outside the default shell PATH at `/usr/local/cuda-13.2`; `nvcc --list-gpu-arch` advertises `compute_87`.
- NVIDIA's Jetson Linux R39.2 Developer Guide says the guide covers R39.2 GA and includes Jetson AGX Orin. This is release-family evidence, not a patch-specific guarantee.

## Feature matrix

| Feature | Current result | Proof still required |
|---|---|---|
| CUDA toolkit/compiler | present; K0–K3 and bounded GPU checks ran 2026-12-07 | Broader numerical/runtime coverage remains required |
| Orin compute capability | queried 2026-12-07: CC 8.7, 16 SMs, Grid max `2147483647 x 65535 x 65535` | Exact module SKU and driver version for that run were not captured |
| MLIR GPU/NVVM | absent locally | pin LLVM revision; build out-of-tree; verify actual lowering and runtime binary load |
| Nsight Systems | installed 2025.6.3; refused CUDA 13.2 pairing | Find a supported isolated tool pairing and collect trace; no profile data exists |
| RT Linux | unresolved | identify kernel config and matching R39.2 RT packages; documentation calls Orin support Developer Preview |
| SPE/IVC | unresolved | matching R39 documentation, installed SDK/channel state, emulator first |
| AUTOSAR Adaptive | unresolved | CAPI exact tag/API/license/support, or label vsomeip strictly as SOME/IP prototype |

## Authoritative platform references

1. NVIDIA Jetson Linux R39.2 Developer Guide (applies to R39.2 GA; Orin product family): https://docs.nvidia.com/jetson/archives/r39.2/DeveloperGuide/index.html
2. NVIDIA R39.2 Real-Time Kernel guide (lists AGX Orin support as Developer Preview; installation requires package and boot changes, not executed): https://docs.nvidia.com/jetson/archives/r39.2/DeveloperGuide/SD/Kernel/RealTimeKernel.html
3. NVIDIA CUDA 13.2 Programming Guide, stream priorities: https://docs.nvidia.com/cuda/archive/13.2.0/cuda-c-programming-guide/index.html

On 2026-12-07 the user stated `aisa-vla-orin` was not running inference or simulation and authorized short GPU tests. The container remained up; AISA-side utilization/latency was not monitored. No package install, power-mode adjustment, or reboot was performed. See dated M1 reports for the narrow GPU results.
