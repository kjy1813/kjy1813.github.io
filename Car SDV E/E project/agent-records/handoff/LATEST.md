# Latest handoff — ZonalSDV

Updated: 2026-12-12 01:08 KST. Author: Hephaestus (OpenCode). Stage M0 / IN_PROGRESS.
- Primary target: Jetson AGX Orin. Optional Nano/MCU/PC later.
- Completed: research design, collaboration and execution archive documentation; first read-only AGX-01 / CP-01 inventory plus follow-up driver/CAN/permissions checks; sanitized environment records; TS-CP-001 NVCC lookup diagnosis.
- Actual AGX work: device confirmed as NVIDIA Jetson AGX Orin Developer Kit. L4T R39.2.1, CUDA/NVCC 13.2, NVRM release build r595_00, limited GPU-node access, and CAN driver state are recorded. The R-01 pure C++ prototype passes 26 standalone checks; no CMake/runtime integration build, benchmark, physical CAN test, or performance result.
- Active claims: AGX-01/CP-01 remains in progress on `sdv/AGX-01-inventory` (PR #1 OPEN); CP-02/R-01 proposal is in progress on `sdv/CP-02-contract-proposal` (PR #2 OPEN); R-01 core prototype is in progress on `sdv/R-01-workload-core`, stacked on PR #2. See BACKLOG.
- Next task: review [CP-02 contract proposal](../../common-platform/CP-02-CONTRACT-PROPOSAL.md) and capture owner decisions before freezing workload/schema values. R-01 core has 26 passing standalone tests but is not a runtime or performance baseline. AGX-01 still has unknown board revision/JetPack and physical CAN readiness; CMake is not installed. CUDA/NVCC 13.2.86 is installed at `/usr/local/cuda-13.2/bin/nvcc`, but its directory is not in PATH; a command-scoped workaround was verified (TS-CP-001). Do not change PATH, packages or device settings without owner approval.
- Read: ../README.md, ../../AGENTS.md, ../../STATUS.md, ../../BACKLOG.md, ../../common-platform/SYSTEM-DESIGN.md, ../../common-platform/CP-02-CONTRACT-PROPOSAL.md, ../../docs/implementation-plan.md.
- Open questions: exact board revision and JetPack release, CUDA driver version, solver and middleware availability, physical CAN transceiver support, development permissions, and implementation repository/path. Owner review required before package/device changes.
- Evidence: [environment snapshot](../environment/ENV-20261211-224804-AGX-ORIN.md); [session report](../sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md).
- Follow-up: [session](../sessions/20261211-231150-KST-HEPHAESTUS-AGX-01-CONT.md); [environment checks](../environment/ENV-20261211-231150-AGX-ORIN.md). No system setting changed.
- CP-02 session: [session report](../sessions/20261211-233027-KST-HEPHAESTUS-CP-02.md); proposed contract only, owner review pending.
- R-01 session: [session report](../sessions/20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD.md); C++17 generic release/accounting prototype, 26 tests pass, [PR #3 OPEN](https://github.com/kjy1813/kjy1813.github.io/pull/3).
- Troubleshooting: [TS-CP-001](../../troubleshooting/TS-CP-001-nvcc-not-on-path.md), cause confirmed; scoped workaround verified; issue remains OPEN pending intended build-environment decision.
- Branch/commit/PR: AGX-01 `sdv/AGX-01-inventory` / [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) OPEN; CP-02 `sdv/CP-02-contract-proposal`, verified head `da0a51c` / [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2) OPEN; R-01 `sdv/R-01-workload-core`, source prototype commit `a460cac` / [PR #3](https://github.com/kjy1813/kjy1813.github.io/pull/3) OPEN, base PR #2 branch. All pushed; review pending.
- Prior source/design commit: `cde6582` (latest main at session start).
- Do not mark AGX-01 or CP-01 completed until missing checks are reviewed and the versioned inventory is accepted.

After each session, update this pointer; session files preserve history. Use TEMPLATE.md. If multiple agents are working, list each active task/branch and unresolved conflict; do not overwrite another agent's progress.
