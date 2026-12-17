# Project status

Updated: 2026-12-18 00:05 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | CP-02 directions owner-approved and contract merged in PR #2 | [Contract](common-platform/CP-02-CONTRACT-PROPOSAL.md), [requirements](docs/requirements.md) |
| R-01 release/accounting core | Implemented under PR #3; existing code reused | Existing 26 checks preserved; CMake/CTest 2/2 and contract-negative driver pass |
| Virtual ECU/workload generator | Deterministic modelled tool under PR #3 | Steady/PerceptionBurst/LoggingBurst CSVs; explicitly MODELED, not runtime measurements |
| Clock diagnostic | Initial AGX CLOCK_MONOTONIC run recorded | 1 ns reported resolution; observed samples only, uncertainty remains UNKNOWN |
| CPU-only baseline | Initial single-thread baseline plus four-arm synthetic runtime diagnostic recorded | Initial baseline: 220/220 on time. Follow-up diagnostic: 200/200 late at a 1 ms deadline; worker count and other settings incomplete; no calibrated application claim |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | Bounded worker/service runtime plus local uncommitted provenance and contention experiment surface under review; PR #5 remains unmerged at its prior remote head | Workspace-local strict build and CTest 16/16 pass. Schema v2 uses one explicit monotonic API, preserves canonical terminal time separately from trace stages, and durably exposes retained queue/event/active-worker fields plus high-water completeness. Configure/build provenance covers contributing source and both CMakeLists, clean/dirty/unknown and unchanged no-op behavior. Short correctness fixtures only; no benchmark. Existing RUNNING/PASS/FAIL, hash and SIGKILL behavior remains covered. Old AGX diagnostic remains unchanged at 200/200 late. See [evidence-integrity session](agent-records/sessions/20261217-235000-KST-SISYPHUS-SW-03-EVIDENCE-INTEGRITY.md) |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Active work / next actions
1. AGX-01 / CP-01 work is recorded on `sdv/AGX-01-inventory`; [PR #1](https://github.com/kjy1813/kjy1813.github.io/pull/1) is MERGED. Board revision/JetPack and physical CAN readiness remain unknown; see BACKLOG and the environment records.
2. Verified: NVRM release build `r595_00`; GPU control/GPU device nodes accessible read/write; CAN interfaces use `mttcan` and are DOWN/CAN STOPPED; the checked device-tree board-ID properties are unavailable; `nvidia-jetpack` meta-package is absent. Exact board revision/JetPack release and physical CAN transceiver readiness remain unknown.
3. Workspace-local CMake 3.28.3, CTest 3.28.3 and Ninja 1.11.1 build PR #3 without system installation or persistent settings. CTest passes 2/2, and `clock_calibration` builds under a project-wide C++14 setting because its target requires C++17; the original 26 checks remain preserved.
4. CP-02 is merged to `main` through PR #2. PR #3 remains OPEN against `main`; consult its live ref for current head and checks. R-01 implementation source commit is `bffb567` (normal merge `43c4f13`). CSV hash correction `7bdb939` and summary hash correction `451acaf` are pushed. Final context audit at immutable head `7ae4f35` verified all seven artifact hashes and found no current stale local/pending claims; no CSV or measured value changed. At that audit head, Prettier failed and Deploy passed; C++ tests are not in CI. Targeted goal/core/CLI QA and context retries passed; security review remains inconclusive because team mode is unavailable, and no independent GitHub approval exists. This entry distinguishes the immutable audit head from the live PR reference. No history rewrite/force-push or merge occurred.
5. Initial clock diagnostics and a five-repeat CPU-only baseline are recorded under `agent-records/experiments/2026-12-13/`. Clock uncertainty remains unknown; the baseline uses an uncalibrated synthetic loop and is not an integrated SDV runtime baseline. Numeric workload values remain configurable/unmeasured.
6. Do not start performance optimization before a matched application-level baseline and observed bottleneck; the current CPU-only synthetic loop is a tool microbaseline, not the runtime baseline.
7. `sdv/SW-03-runtime` is a separate branch stacked on the open C++ CI branch. PR #5 is OPEN at its prior published head; new provenance/contention/evidence-integrity changes are local/NOT_SYNCED pending lead review. Fresh local strict build/CTest 16/16 and CLI complete/disabled/loss paths pass. Build provenance refreshes for contributing source and CMake configuration, remains a no-op for an unchanged tree, and records unavailable Git observations as null. The old measured synthetic run remains 200/200 late with incomplete invocation metadata and was not reproduced. Run controlled AGX comparisons only after code/schema review.
8. EE-02 v0.1 typed mapping validator is under `common-platform/` on `sdv/EE-02-mapping-validator`; PR #6 is OPEN against PR #4 and the C++ matrix checks pass. Its model is explicitly AI-proposed; no optimizer or performance claim is included.

## Open decisions
- Exact MCU board, CAN FD transceivers, Ethernet adapter/switch and budget.
- Primary middleware: vSomeIP candidate; DDS/Zenoh only if justified.
- MCU OS: FreeRTOS or Zephyr after board check.
- Linux real-time policy/clock precision and feasible deadlines.
- Implementation source location is approved inside this project, initially under `common-platform/`; future moves require an explicit decision/ADR.

## Performance / troubleshooting status
- Performance-first policy and candidate KPI: DRAFT, see docs/performance-plan.md. CPU-only single-thread and multi-worker synthetic diagnostics are measured; calibrated P1/P2 application-level baselines and final thresholds remain unmeasured/unfrozen.
- Troubleshooting register contains TS-CP-001 (NVCC installed but missing from PATH); cause confirmed and one-command workaround verified. Workspace-local CMake initially required a command-scoped `LD_LIBRARY_PATH` for extracted `librhash`; no package or system setting was changed.
- Achievement register initialized; no verified improvement claims yet.

## Hardware decision (2026-12-11)
- **DECIDED:** AGX Orin is the primary and sufficient initial target for both P1 and P2. See [ADR-0002](docs/adr/0002-agx-orin-first.md).
- Orin Nano, MCU and PC are OPTIONAL extensions gated on verified AGX-only baseline and a justified need for physical distributed networking, RTOS or HIL evidence. Availability of owned Nano is not a prerequisite.
- Immediate next action: obtain independent PR #3 review; recover missing runtime invocation settings and repeat the scheduler/tracing diagnostic with randomized matched conditions and a controlled sub-deadline work sweep. No physical CAN or HIL measurements are claimed.

## Detailed research plan v0.2
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Research hypotheses remain PROPOSED; R-01 release/accounting core is an implementation prototype, not a measured result.
- Current branch has a multi-worker service/runtime prototype and a first measured synthetic CPU diagnostic. Its all-late result is a negative finding for the recorded 1 ms configuration, not a calibrated application bottleneck attribution. Recover complete run metadata and repeat controlled measurements before any adaptive optimization.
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
Initialized 2026-12-11 KST: agent-records/ with environment, session, experiment, results, review and handoff templates. AGX inventory, TS-CP-001, CP-02 and R-01 records are indexed. R-01 now has CMake/CTest unit and contract-negative checks, a modelled workload generator, initial clock diagnostics and a narrowly scoped measured CPU-only baseline; full service/runtime and application-cost calibration remain unverified. See agent-records/handoff/LATEST.md and timestamped records.
