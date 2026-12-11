# Project status

Updated: 2026-12-12 02:49 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | CP-02 initial design directions owner-approved; R-01 implementation and clock calibration not started | [Contract proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md), docs/requirements.md |
| Virtual ECU and baseline | PLANNED | no code or measurement yet |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | PLANNED | no implementation yet |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Active work / next actions
1. AGX-01 / CP-01 work is recorded on `sdv/AGX-01-inventory`; [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) is MERGED. Board revision/JetPack and physical CAN readiness remain unknown; see BACKLOG and the environment records.
2. Verified: NVRM release build `r595_00`; GPU control/GPU device nodes accessible read/write; CAN interfaces use `mttcan` and are DOWN/CAN STOPPED; the checked device-tree board-ID properties are unavailable; `nvidia-jetpack` meta-package is absent. Exact board revision/JetPack release and physical CAN transceiver readiness remain unknown.
3. Local CMake/Ninja copies were extracted under `/home/junyeong/Car_project/.tools/`; system installation was not completed. CUDA toolkit/NVCC 13.2 is installed but NVCC requires the command-scoped PATH workaround in TS-CP-001. No persistent PATH/device setting changed.
4. CP-02 / R-01 is on `sdv/CP-02-contract-proposal`; [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2) is OPEN against `main`. Owner-approved directions are documented; numeric synthetic inputs and measured timing uncertainty remain configurable/unmeasured. R-01 code/tests and AGX clock calibration have not started. Current continuation documentation edits are local and uncommitted. See [proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md).
5. Do not start performance optimization before a measured baseline and observed bottleneck.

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

## AGX-01 follow-up (2026-12-11)
- NVRM driver release build `r595_00` recorded with build-host identifiers omitted. Exact JetPack version and board revision remain unavailable from queried package/device-tree data.
- GPU control/GPU nodes are readable and writable by this process; nvmap is readable but not writable. This is not a complete permission audit.
- `can0` and `can1` are `mttcan`, DOWN/CAN STOPPED with 50 MHz controller clocks. No physical bus, bitrate, transceiver or termination test was performed.
- README now distinguishes the recorded AGX environment inventory from still-unperformed project implementation and performance benchmarking.

## Agent execution archive
Initialized 2026-12-11 KST: agent-records/ with environment, session, experiment, results, review and handoff templates. First actual AGX read-only session and TS-CP-001 tool lookup diagnosis are recorded under AGX-01/CP-01; no project build or benchmark has been recorded. Inventory remains IN_PROGRESS. See agent-records/handoff/LATEST.md and the timestamped environment/session and troubleshooting records.
