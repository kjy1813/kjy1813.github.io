# Project status

Updated: 2026-12-12 03:36 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | CP-02 directions owner-approved; PR #2 review corrections in progress; R-01 core prototype is on PR #3 | [Contract](common-platform/CP-02-CONTRACT-PROPOSAL.md), [requirements](docs/requirements.md), [PR #3 session](agent-records/sessions/20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD.md) |
| Virtual ECU and baseline | PLANNED | no code or measurement yet |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | R-01 release/accounting core prototype under review; integrated runtime PLANNED | PR #3; no runtime integration or benchmark yet |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Active work / next actions
1. AGX-01 / CP-01 work is recorded on `sdv/AGX-01-inventory`; [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) is MERGED. Board revision/JetPack and physical CAN readiness remain unknown; see BACKLOG and the environment records.
2. Verified: NVRM release build `r595_00`; GPU control/GPU device nodes accessible read/write; CAN interfaces use `mttcan` and are DOWN/CAN STOPPED; the checked device-tree board-ID properties are unavailable; `nvidia-jetpack` meta-package is absent. Exact board revision/JetPack release and physical CAN transceiver readiness remain unknown.
3. CMake 3.28.3, CTest 3.28.3 and Ninja 1.11.1 are available as workspace-local copies under `$CAR_PROJECT/.tools/root/usr`; no system packages or persistent settings were changed. CUDA/NVCC 13.2 is installed and its command-scoped PATH workaround is in TS-CP-001.
4. CP-02 owner-approved directions and review corrections are in [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2), OPEN against `main`; internal re-review is pending and the repository-wide Prettier check remains an existing gate. R-01 implementation is in [PR #3](https://github.com/kjy1813/kjy1813.github.io/pull/3), OPEN and stacked on PR #2; 26 standalone checks have been recorded and locally reproduced. CMake/CTest, clock calibration and integrated workload baseline remain pending. Synthetic numeric inputs remain configurable/unmeasured.
5. Do not start performance optimization before a measured baseline and observed bottleneck.

## Open decisions
- Exact MCU board, CAN FD transceivers, Ethernet adapter/switch and budget.
- Primary middleware: vSomeIP candidate; DDS/Zenoh only if justified.
- MCU OS: FreeRTOS or Zephyr after board check.
- Linux real-time policy/clock precision and feasible deadlines.
- Implementation source location is approved inside this project, initially under `common-platform/`; future moves require an explicit decision/ADR.

## Performance / troubleshooting status
- Performance-first policy and candidate KPI: DRAFT, see docs/performance-plan.md. Baselines not measured, final thresholds not frozen.
- Troubleshooting register contains TS-CP-001 (NVCC installed but missing from PATH); cause confirmed and one-command workaround verified. No project build failure observed.
- Achievement register initialized; no verified improvement claims yet.

## Hardware decision (2026-12-11)
- **DECIDED:** AGX Orin is the primary and sufficient initial target for both P1 and P2. See [ADR-0002](docs/adr/0002-agx-orin-first.md).
- Orin Nano, MCU and PC are OPTIONAL extensions gated on verified AGX-only baseline and a justified need for physical distributed networking, RTOS or HIL evidence. Availability of owned Nano is not a prerequisite.
- Immediate next action: finish R-01 contract synchronization and CMake/CTest integration, then run a CPU-only clock calibration and a clearly scoped generator/accounting baseline. No physical CAN or HIL measurements are claimed.

## Detailed research plan v0.2
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Research hypotheses remain PROPOSED; R-01 release/accounting core is an implementation prototype, not a measured result.
- Next implementation: complete the approved R-01 contract core and CMake/CTest integration, then establish a reproducible local workload baseline. Do not implement adaptive optimization before a baseline and observed bottleneck evidence.
- Open choices requiring owner review/evidence: resource budgets, nominal/robust trade-off, application freshness requirements, acceptable AI Goodput loss, solver availability on ARM64, and exact kernel capabilities. Record in research-charter.md/ADR.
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
