# Project status

Updated: 2026-12-12 01:08 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | CP-02 proposal in progress; owner review pending | [Contract proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md), docs/requirements.md |
| Virtual ECU and baseline | R-01 generic release/accounting core prototype | 26 standalone checks; no integrated baseline or benchmark |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | PLANNED | no implementation yet |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Active work / next actions
1. AGX-01 / CP-01 is claimed by Hephaestus (OpenCode) on `sdv/AGX-01-inventory`, started 2026-12-11 22:48 KST and continued 23:11 KST; read-only follow-up and closeout records are pushed to [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) (OPEN). See BACKLOG active claims and final log sync entry.
2. Verified: NVRM release build `r595_00`; GPU control/GPU device nodes accessible read/write; CAN interfaces use `mttcan` and are DOWN/CAN STOPPED; the checked device-tree board-ID properties are unavailable; `nvidia-jetpack` meta-package is absent. Exact board revision/JetPack release and physical CAN transceiver readiness remain unknown.
3. CMake is absent. CUDA toolkit/NVCC 13.2 is installed but NVCC requires the command-scoped PATH workaround in TS-CP-001. Do not install packages or alter persistent PATH/device settings without owner approval. CP-02 is currently a proposal only; implementation/freeze waits on inventory review and owner decisions.
4. CP-02 / R-01 proposal is on `sdv/CP-02-contract-proposal`, [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2) OPEN and stacked on PR #1. Workload, signal, accounting and clock fields remain PROPOSED; owner choices remain open and no implementation is frozen. See [proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md).
5. R-01 core prototype is on `sdv/R-01-workload-core`, stacked on PR #2; 26 direct G++ checks pass. It covers periodic release arithmetic and terminal accounting only, not serialization or runtime integration. [PR #3](https://github.com/kjy1813/kjy1813.github.io/pull/3) is OPEN for review.
6. Do not start performance optimization before a measured baseline and observed bottleneck.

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
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Methods remain PROPOSED with no performance results. R-01 has a parameterized release/accounting prototype only; no end-to-end workload or runtime implementation.
- First actionable deliverable: AGX-01 inventory, then WP0–WP2 in docs/implementation-plan.md (schema, simulator, measured instrumentation). A parameterized R-01 release/accounting core prototype exists; no canonical schema values, virtual ECU, clock calibration or end-to-end baseline is frozen or measured. Do not implement an adaptive method before baseline and root-cause evidence.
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
Initialized 2026-12-11 KST: agent-records/ with environment, session, experiment, results, review and handoff templates. AGX inventory, TS-CP-001, CP-02 proposal and R-01 prototype sessions are recorded. R-01 is verified only by a standalone host test; no CMake/runtime integration build or performance benchmark is recorded. AGX-01 and CP-02 review remain open. See agent-records/handoff/LATEST.md and timestamped records.
