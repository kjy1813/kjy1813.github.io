# Repository notes

- `/home/junyeong/sig_project/` is the unified working root for this session; keep all project source, reports, container files, experiment artifacts, and AI handoffs here.
- Before project work, read the latest `SIG_compiler_project/log.md` from the GitHub website mirror for collaborator updates; the local `log.md` is only a snapshot and may lag. Append to the GitHub log only when the user explicitly asks; include a KST timestamp, work summary, and status.
- `/home/junyeong/kjy1813.github.io/SIG_compiler_project/` is a separate website-repository mirror. Do not stage, overwrite, or publish website files as part of this worktree unless explicitly asked; preserve unrelated website changes.
- `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` is the project specification; follow its M0 → M1 → M2 → M3 order and do not start RTOS/AUTOSAR/SPE work before the Core gates pass.
- Re-check the live Jetson environment before building or benchmarking; snapshots in `reports/` are dated evidence, not permanent machine facts.
- The current CUDA Toolkit is under `/usr/local/cuda-13.2`; `nvcc` is not on the shell `PATH`, so use the explicit path only after confirming it still exists.
- An `aisa-vla-orin` container is active on the device. Do not stop, alter, or compete with existing research workloads; obtain a safe GPU test window before GPU benchmarks.
- Project container definition is under `containers/`; it uses an Ubuntu 24.04 ARM64 base and mounts the host CUDA 13.2 Toolkit read-only because no public R39.2.1 L4T base tag was found. GPU remains shared; do not benchmark without a safe window.
- Build/start the dev container with the commands in `docs/container_workflow.md` from this project root; compile/test with CMake/Ninja inside it. `rtmlir_cuda_correctness --gpu` launches kernels and requires a safe test window. No `--privileged`, host networking, or host package changes.
- Never run package/OS/JetPack/CUDA/driver/kernel/boot/power-mode/Device-Tree/SPE firmware changes, privileged RT setup, or reboot without explicit user approval and a rollback plan.
- Treat CUDA stream priority as a hint, not in-flight preemption; implement cooperative scheduling only at independently executable kernel boundaries. Do not claim WCET, hard real-time, AUTOSAR certification, or unmeasured improvement.
- This worktree is initialized on `main` but has no project commits; do not claim a commit hash or configure guessed author data. Check `gh auth status` before publishing. Do not modify `log.md` unless the user explicitly asks.

## Follow-up project gate (2026-12-17 KST)

- Four planned research folders are indexed in README.md: E1 through E4. They are future extensions, not new tasks in the current M1/M2/M3 work. Do not activate them before RT-MLIR M0–M7 acceptance evidence and explicit user approval.
- On activation, read that folder's README.md in full. Re-check the live environment and the latest GitHub branch/SHA rather than assuming historical branch names or reports are current. Use an independent build directory and keep all tests within the permitted civilian, non-actuating scopes described in the plans.
- Implement only the proposed feature justified by a reproduced baseline problem. Retain correctness, reproducible data, and negative results. No claims of unverified performance, novelty or certification. Do not modify parent CMake, project logs or shared hardware settings as a side effect.
