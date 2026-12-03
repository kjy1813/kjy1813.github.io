# Project Log

## 2026-12-03 12:00 KST — M0/M1 progress (Hephaestus)

- M0: recorded the live AGX Orin / L4T 39.2.1 / Ubuntu 24.04.4 / CUDA 13.2.86 environment, feasibility limits, and preliminary related-work risks. No host package, kernel, power, boot, or firmware settings were changed.
- Container: built and started `rt-mlir-dev:ubuntu24.04-cuda13.2` using a pinned Ubuntu 24.04 ARM64 base and read-only host CUDA mount. The existing `aisa-vla-orin` container was left running.
- M1 code: implemented K0 vector add, K1 naive GEMM, K2 tiled GEMM, and K3 full-K output-row slicing, with host-side input/range contracts and a deterministic CPU-reference correctness harness.
- Verified inside the project container: CMake configure/build succeeded for `sm_87`; host contract CTest passed 1/1; `cuobjdump` found four `sm_87` cubins; CLI help and invalid-option behavior were checked.
- Not run: CUDA Runtime device query, any GPU kernel/correctness test, Compute Sanitizer, Nsight trace, or performance benchmark. The `--gpu` test option remains disabled operationally until a safe GPU window is available because `aisa-vla-orin` is active.
- Current status: M1 is **not complete**; numerical correctness on-device, scheduling boundary behavior, event/CPU timing, and baseline measurements remain open. LLVM/MLIR version selection and NVVM compatibility are also open.
- Storage status: project files are in `SIG_compiler_project/` in the local website checkout but are not yet committed/published. This log entry alone is being published; unrelated website changes are excluded.
