# Project status

Updated: 2026-12-11 23:05 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | Draft | docs/requirements.md |
| Virtual ECU and baseline | PLANNED | no code or measurement yet |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | PLANNED | no implementation yet |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Active work / next actions
1. AGX-01 / CP-01 is claimed by Hephaestus (OpenCode) on `sdv/AGX-01-inventory`, started 2026-12-11 22:48 KST; initial read-only snapshot is recorded and pushed in [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) (OPEN). See BACKLOG active claims.
2. Complete board revision, exact JetPack/CUDA driver details, physical CAN transceiver readiness, development-permission, middleware/solver, and CMake checks. Current evidence: Ubuntu 24.04.4, L4T R39.2.1, AGX Orin confirmed; CUDA toolkit/NVCC 13.2 installed but NVCC is not on PATH (root cause/workaround: TS-CP-001); CMake absent. Nsight Systems and GDB are available; no packages or persistent device settings changed.
3. After inventory review, continue CP-02/R-01 workload and vehicle signal/interface model, then EE-01 and SW-01.
4. Do not start performance optimization before a measured baseline and observed bottleneck.

## Open decisions
- Exact MCU board, CAN FD transceivers, Ethernet adapter/switch and budget.
- Primary middleware: vSomeIP candidate; DDS/Zenoh only if justified.
- MCU OS: FreeRTOS or Zephyr after board check.
- Linux real-time policy/clock precision and feasible deadlines.
- Separate implementation repository vs this project subtree (currently documentation hub only).

## Performance / troubleshooting status
- Performance-first policy and candidate KPI: DRAFT, see docs/performance-plan.md. Baselines not measured, final thresholds not frozen.
- Troubleshooting register contains TS-CP-001 (NVCC installed but missing from PATH); cause confirmed and one-command workaround verified. No project build failure observed.
- Achievement register initialized; no verified improvement claims yet.

## Hardware decision (2026-12-11)
- **DECIDED:** AGX Orin is the primary and sufficient initial target for both P1 and P2. See [ADR-0002](docs/adr/0002-agx-orin-first.md).
- Orin Nano, MCU and PC are OPTIONAL extensions gated on verified AGX-only baseline and a justified need for physical distributed networking, RTOS or HIL evidence. Availability of owned Nano is not a prerequisite.
- Immediate next action: AGX inventory + reproducible local virtual ECU baseline. No physical hardware measurements performed yet.

## Detailed research plan v0.2
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Both PROPOSED, no code or results.
- First actionable deliverable: AGX-01 inventory, then WP0–WP2 in docs/implementation-plan.md (schema, simulator, measured instrumentation). Do not implement adaptive method before baseline and root-cause evidence.
- Open choices requiring owner review/evidence: canonical workload, resource budgets, nominal/robust trade-off, application freshness requirements, acceptable AI goodput loss, solver availability on ARM64, deployment repository, exact kernel capabilities. Record in research-charter.md/ADR.
- Literature screening based on public abstracts and technical documentation; no comprehensive prior-art or reproducibility claim.

## First AGX inventory observations (2026-12-11)
- Confirmed on device: NVIDIA Jetson AGX Orin Developer Kit; Ubuntu 24.04.4 LTS; kernel 6.8.12-tegra; L4T R39.2.1; 12 online CPUs; MODE_50W; read-only telemetry tools available.
- Toolchain findings: CMake is not installed. CUDA toolkit 13.2/NVCC 13.2.86 are installed, but the NVCC directory is missing from PATH; a process-scoped workaround is verified in TS-CP-001. Python TensorRT binding unavailable; TensorRT shared library package installed. Exact JetPack version, board revision and driver details remain unverified.
- Profiling/debug: Nsight Systems 2025.6.3 and GDB 15.1 available; `perf`, `nvprof`, `strace` and `valgrind` unavailable.
- Network: can0/can1 are DOWN and use `mttcan`; vcan0 is not configured (vcan module metadata is available). No physical transceiver readiness or bus validation was established; no interface was changed.
- This is an initial environment snapshot, not a code build, benchmark, sustained thermal test or performance result. See session, environment and TS-CP-001 records for commands, observed values, exit codes, root cause and limitations.

## Agent execution archive
Initialized 2026-12-11 KST: agent-records/ with environment, session, experiment, results, review and handoff templates. First actual AGX read-only session and TS-CP-001 tool lookup diagnosis are recorded under AGX-01/CP-01; no project build or benchmark has been recorded. Inventory remains IN_PROGRESS. See agent-records/handoff/LATEST.md and the timestamped environment/session and troubleshooting records.
