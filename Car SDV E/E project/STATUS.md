# Project status

Updated: 2026-12-18 03:01 KST | M0 / IN_PROGRESS

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | IN_PROGRESS: initial AGX snapshot captured; follow-up checks remain | [ENV-20261211-224804-AGX-ORIN](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md), [AGX-01 session](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| Requirements / topology / interface | CP-02 directions owner-approved and contract merged in PR #2 | [Contract](common-platform/CP-02-CONTRACT-PROPOSAL.md), [requirements](docs/requirements.md) |
| R-01 release/accounting core | Implemented under PR #3; existing code reused | Existing 26 checks preserved; CMake/CTest 2/2 and contract-negative driver pass |
| Virtual ECU/workload generator | Deterministic modelled tool under PR #3 | Steady/PerceptionBurst/LoggingBurst CSVs; explicitly MODELED, not runtime measurements |
| Clock diagnostic | Initial AGX CLOCK_MONOTONIC run recorded | 1 ns reported resolution; observed samples only, uncertainty remains UNKNOWN |
| CPU-only baseline | Initial single-thread baseline plus separate runtime scheduler diagnostic recorded | Initial baseline: 220/220 on time. Scheduler diagnostic: 200/200 late at 1 ms; worker count and other invocation settings not retained; no calibrated application claim |
| E/E feasibility validator | REVIEW in PR #6 on `sdv/EE-02-mapping-validator`; typed implementation is under the owner-approved `common-platform/` source location; v0.1 API remains an AI proposal | Local common-platform CMake/CTest 3/3 and direct 17-check mapping API driver pass; hosted C++ project matrix checks pass. No optimizer or performance claim |
| E/E mapping baselines | REVIEW: source `ee16dc0`/`1a303ca` adds bounded oracle/BFS, multi-choice fixture and original-vs-BFS harness | Standalone host CTest 12/12; combined source overlay CTest 26/26. [AGX routing/placement run](agent-records/experiments/2026-12-18/RUN-20261218-EE03-ROUTE-PLACEMENT-RPT5/summary.md) retains 30 paired-order route outputs and five synthetic placement outputs. Objective remains AI-proposed; no solver, generalized improvement, physical-network or architecture-superiority claim |
| R-03 objective isolation | REVIEW / local NOT_SYNCED host correctness | Fixed A/B/X fixture: complete C++ enumeration and optional SciPy 1.11.4 MILP both choose nominal X→ECU2 and robust X→ECU1 with exact requested vectors; SciPy status 0/gap 0.0 and actual C++ validator match. Normal CTest 16/16, optional CTest 18/18. Narrow CPU-only fixture, not general solver support or a performance result |
| E/E full mapping route comparison | REVIEW / local NOT_SYNCED host correctness | Route-only callback runs exact `0d66168` full-path reference or current BFS through shared communication-aware greedy placement, validation and evaluation. Four/five-middle-node sparse/dense tests match candidate, assignments, routes, validation, lexicographic objective and every detailed metric; guard/BFS truncation proves nothing. Strict clean CTest 19/19; no AGX timing run or performance claim |
| SDV runtime and integration | Minimal worker/service runtime and signal validation prototype in separate PR #5; not merged | Fresh local CMake/CTest 9/9 including lifecycle/accounting, startup failure, signal and CLI checks; review fixes are pushed and hosted C++ checks pass. Synthetic AGX scheduler run is negative and worker count is unknown. See live PR #5 and run evidence in that branch. |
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
7. EE-02 v0.1 validator is an AI-proposed in-memory model under `common-platform/include/ee/` and `common-platform/src/`; numeric values remain configurable. PR #6 is open against PR #4; local CTest 3/3, direct mapping API driver and hosted C++ matrix checks pass. It validates only the supplied mapping and is not an optimizer or proof that no feasible mapping exists.
8. PR #5 (`sdv/SW-03-runtime`) is open against the C++ CI branch; local review fixes pass CTest 9/9 and runtime CLI surface checks, and hosted C++ checks pass. It remains unmerged and the synthetic run's worker count is unrecorded, so no multi-worker measurement claim is supported.
9. EE-03 adds an evaluator, deterministic manual/two greedy baselines, bounded tiny exhaustive oracle and `ee03-small-placement-v1` JSONL CLI. Four functions each have two node choices across three five-node topologies with equal aggregate modeled resources. Independent enumeration matches each complete 16-assignment oracle; CTest 12/12 was reported before the current evidence archive and combined source CTest passed 26/26. The new commits await push at this entry.
10. The `mapping_path_compare` preserves the original `canonical_paths` from `0d66168` behind a complete bounded preflight. Thirty paired-order sparse/dense comparisons selected identical routes; dense six-middle-node reference materialized 1,956 paths versus one for BFS. Raw elapsed samples and all limitations are in the archived run; no generalized speedup, RSS measurement or complete mapping before/after attribution is claimed.
11. The fixed [R-03 objective fixture](ee-architecture/OBJECTIVE-ISOLATION-FIXTURE.md) keeps the legacy lexicographic evaluator/oracle unchanged. Full two-assignment C++ enumeration reports nominal ECU2 peaks `[500000,450000,900000]`, sum 1,850,000 ppm/mean 616,666.67 ppm, while robust ECU1 reports `[700000,650000,600000]`, worst 700,000 ppm/nominal mean 650,000 ppm. Optional installed SciPy reproduces both with status 0, gap 0.0 and C++ revalidation; no full topology/link/separation MILP claim.
12. `mapping_greedy_compare` changes only the route lookup inside the existing communication-aware greedy implementation. A complete bounded all-pairs preflight precedes any historical enumeration; guard or BFS truncation emits unknown equivalence. JSONL includes graph/seed/order/limits/source revisions, individual full-mapping/routing/combined validator-evaluator times, mappings/objectives and exact equivalence fields. Host smoke output is correctness evidence only; controlled AGX execution remains for the lead after review/commit.

## Open decisions
- Exact MCU board, CAN FD transceivers, Ethernet adapter/switch and budget.
- Primary middleware: vSomeIP candidate; DDS/Zenoh only if justified.
- MCU OS: FreeRTOS or Zephyr after board check.
- Linux real-time policy/clock precision and feasible deadlines.
- Implementation source location is approved inside this project, initially under `common-platform/`; future moves require an explicit decision/ADR.

## Performance / troubleshooting status
- Performance-first policy and candidate KPI: DRAFT, see docs/performance-plan.md. The single-thread baseline and synthetic runtime diagnostic are measured; calibrated P1/P2 application-level baselines and final thresholds remain unmeasured/unfrozen.
- Troubleshooting register contains TS-CP-001 (NVCC installed but missing from PATH); cause confirmed and one-command workaround verified. Workspace-local CMake initially required a command-scoped `LD_LIBRARY_PATH` for extracted `librhash`; no package or system setting was changed.
- Achievement register initialized; no verified improvement claims yet.

## Hardware decision (2026-12-11)
- **DECIDED:** AGX Orin is the primary and sufficient initial target for both P1 and P2. See [ADR-0002](docs/adr/0002-agx-orin-first.md).
- Orin Nano, MCU and PC are OPTIONAL extensions gated on verified AGX-only baseline and a justified need for physical distributed networking, RTOS or HIL evidence. Availability of owned Nano is not a prerequisite.
- Immediate next action: obtain independent review on runtime PR #5 and EE-02; complete the E/E validator vertical slice, then repeat the runtime scheduler/tracing experiment with complete invocation metadata and matched conditions. No physical CAN or HIL measurements are claimed.

## Detailed research plan v0.2
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Research hypotheses remain PROPOSED; R-01 release/accounting core is an implementation prototype, not a measured result.
- Current branch contains an E/E candidate-mapping feasibility validator; the runtime prototype exists on separate PR #5. The measured 1 ms run is all-late with incomplete worker/config metadata. Do not implement optimizer or adaptive scheduling claims before valid application-level baselines and a selected bottleneck.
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
