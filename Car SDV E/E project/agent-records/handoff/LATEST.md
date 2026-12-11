# Latest handoff — ZonalSDV

Updated: 2026-12-11 22:57 KST. Author: Hephaestus (OpenCode). Stage M0 / IN_PROGRESS.
- Primary target: Jetson AGX Orin. Optional Nano/MCU/PC later.
- Completed: research design, collaboration and execution archive documentation; first read-only AGX-01 / CP-01 inventory session and sanitized environment snapshot.
- Actual AGX work: device confirmed as NVIDIA Jetson AGX Orin Developer Kit. Initial OS/L4T/toolchain/power/thermal/interface checks recorded. No project build, benchmark, physical CAN test, measured performance result, or troubleshooting incident.
- Active claim: Hephaestus (OpenCode), `sdv/AGX-01-inventory`, started 2026-12-11 22:48 KST. Claim/status in BACKLOG.
- Next task: complete AGX-01 missing inventory (board revision, JetPack/CUDA/driver, profiling tools, CAN readiness, permissions). CMake and NVCC are not installed/on PATH; do not modify the environment before owner approval. Then proceed to CP-02/R-01 workload/interface specification and R-02 instrumentation.
- Read: ../README.md, ../../AGENTS.md, ../../STATUS.md, ../../BACKLOG.md, ../../common-platform/SYSTEM-DESIGN.md, ../../docs/implementation-plan.md.
- Open questions: exact board revision and JetPack release, CUDA runtime/driver version, solver and middleware availability, profiling capabilities, physical CAN support, development permissions, and implementation repository/path. Owner review required before package/device changes.
- Evidence: [environment snapshot](../environment/ENV-20261211-224804-AGX-ORIN.md); [session report](../sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md).
- Branch/commit/PR: `sdv/AGX-01-inventory`; initial pushed commit `40606b3`; five scoped evidence commits; [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) is OPEN and not merged. Sync status PUSHED; review pending.
- Prior source/design commit: `cde6582` (latest main at session start).
- Do not mark AGX-01 or CP-01 completed until missing checks are reviewed and the versioned inventory is accepted.

After each session, update this pointer; session files preserve history. Use TEMPLATE.md. If multiple agents are working, list each active task/branch and unresolved conflict; do not overwrite another agent's progress.
