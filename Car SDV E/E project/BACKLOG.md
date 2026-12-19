# Backlog

Status values: PLANNED, IN_PROGRESS, BLOCKED, REVIEW, VERIFIED. Tasks begin PLANNED; record active owners, branches, scope and blockers in the claim table before work.

| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| CP-01 | P0 | Inventory hardware and toolchains | — | versioned environment record |
| CP-02 | P0 | Workload, interfaces, clock model | CP-01 | reviewed schema and clock error plan |
| CP-03 | P0 | Virtual ECU simulator and repeatable baseline | CP-02 | fixed-seed runs, unit tests |
| CP-04 | P1 | Optional MCU RTOS/physical CAN expansion (decision gated) | CP-03, CP-05 | justification, bill of materials, isolated bench trace if approved |
| CP-05 | P0 | Timestamp and benchmark collection | CP-03 | documented clock and loss accounting |
| EE-01 | P0 | Distributed, Domain, Zonal models | CP-02 | equivalent workload and topology diagrams |
| EE-02 | P0 | Function graph, hard constraints, manual baseline | EE-01 | constraint validator with infeasible cases |
| EE-03 | P0 | Greedy + MILP mapping optimizer | EE-02 | comparison on same instances, solver gap |
| EE-04 | P0 | Network and architecture verification | EE-03, CP-05 | measured/modelled results distinguished |
| EE-05 | P1 | AGX local process failure recovery; physical ECU fallback only if extended | EE-01, SW-02 | simulated fault-domain limitation and test report |
| SW-01 | P0 | Versioned vehicle service contract | CP-02 | contract tests |
| SW-02 | P0 | Service gateway/middleware lifecycle | SW-01, CP-03 | restart and invalid/stale input tests |
| SW-03 | P0 | FIFO/static priority/EDF baselines | SW-02, CP-05 | same workload and queue semantics |
| SW-04 | P0 | Adaptive mixed-criticality runtime | SW-03 | ablation and deadline/AI trade-off |
| SW-05 | P0 | Automated integration/regression test harness | SW-02 | repeatable pass/fail reports |
| SW-06 | P1 | AGX AI workload and local service failure recovery | SW-04 | controlled same-AGX contention and recovery evidence |
| SW-07 | P2 | OTA/rollback sandbox prototype | SW-05 | version compatibility and rollback tests |
| DOC-01 | P0 | Safety requirements and traceability | CP-02 | reviewable requirement-to-test matrix |
| DOC-02 | P0 | Two distinct technical reports and demo | EE-04, SW-05 | results linked to raw evidence |
| DOC-03 | P1 | Literature/standards review | — | sources, versions, limits recorded |

## Claim template
ID / owner / start timestamp KST / branch / files / status / blocker / expected evidence. Update this table or add an adjacent task note before starting.

## Active claims
| ID | Owner / tool | Start (KST) | Branch | Scope / target files | Status / blocker | Expected evidence |
|---|---|---|---|---|---|---|
| AGX-01 / CP-01 | Hephaestus (OpenCode) | 2026-12-11 22:48 KST; continuation 23:11 KST | `sdv/AGX-01-inventory` | `README.md`, `agent-records/environment/`, `agent-records/sessions/`, `troubleshooting/`, `STATUS.md`, `BACKLOG.md`, `log.md`, `agent-records/handoff/LATEST.md` | IN_PROGRESS; PR #1 MERGED. Board revision/JetPack unknown; CMake absent at inventory time. NVCC command-scoped workaround verified; no persistent PATH change. CAN driver exists but controllers STOPPED and physical transceiver readiness unknown. | Sanitized environment/session evidence, reproducible command outcomes, truthful project status, explicit unresolved hardware/toolchain decisions |
| CP-02 contract | Hephaestus (OpenCode) | 2026-12-11 23:30 KST; continuations 2026-12-12 | `sdv/CP-02-contract-proposal` | Contract, system design, validation and run-evidence schema | VERIFIED: owner-approved directions reviewed and PR #2 merged to `main` as `6a1664f`; synthetic numeric values remain configurable/unmeasured. | Reviewed CP-02 schema, clock uncertainty plan, and sanitized run-record template |
| R-01 core / CP-03 prep | Hephaestus (OpenCode) | 2026-12-12 00:36 KST; continued 2026-12-13 | `sdv/R-01-workload-core` | `common-platform/include/cp02/`, `src/`, `tests/`, `tools/`, CMake/CTest, experiment/session records | IN_PROGRESS; normal merge `43c4f13`; PR #3 remains OPEN against main (see live PR ref). Implementation source commit `bffb567`. Original 26 checks and contract-negative driver pass. TTL/run-ID/C++17 boundaries are covered. Baseline CSV hash correction was pushed in `7bdb939`; summary hash correction was pushed in `451acaf`. Final context audit at `7ae4f35` verified all seven artifact hashes and no current stale local/pending tracking; no CSVs or measurements changed. Goal/core/QA/context checks pass; security remains INCONCLUSIVE and no GitHub approval exists. Bounded service runtime/signal prototype is now on separate PR #5; the first synthetic scheduler run is all-late and worker/config metadata are incomplete. | Obtain independent PR #3 review; preserve negative runtime result and repeat with complete config; do not claim application performance until matched baseline and calibrated costs exist |
| EE-02 v0.1 mapping validator | Hephaestus (OpenCode) | 2026-12-14 04:44 KST | `sdv/EE-02-mapping-validator` | `common-platform/include/ee/`, `common-platform/src/mapping_*`, `common-platform/tests/`, CMake, E/E design and execution records | REVIEW in PR #6; AI-proposed C++17 validator-only slice; numeric capacities/costs remain configurable; no optimizer or owner conclusion included. Local CTest 3/3, direct 17-check API driver, and hosted C++ matrix pass. | Independent review of structured invalid-model/invalid-mapping/infeasible/feasible results and the assignment, affinity/interfaces, scenario CPU/RAM/deadline, relation, route, rational traffic and bandwidth constraints |
| EE-03 mapping baselines | Sisyphus-Junior (OpenCode) | 2026-12-14 20:47 KST; resumed 2026-12-17 | `sdv/EE-02-mapping-validator` | `common-platform/include/ee/mapping*.hpp`, `common-platform/src/mapping_*`, `common-platform/tests/mapping_*`, `common-platform/CMakeLists.txt`, E/E baseline docs and execution records | REVIEW; local NOT_SYNCED changes; clean host CTest 7/7 plus direct mapping checks pass; no solver dependency or performance benchmark | Review aggregate/detailed metrics, deterministic baselines, bounded tiny exhaustive oracle and documented UNKNOWN/search limitations |
| EE-03 bounded path search | Sisyphus-Junior (OpenCode) | 2026-12-17 22:36 KST; greedy-BFS continuation, exact start not captured | current worktree (`0d66168`) | `common-platform/include/ee/mapping*.hpp`, `common-platform/src/mapping_routing.cpp`, `common-platform/src/mapping_exhaustive.cpp`, `common-platform/src/mapping_greedy.cpp`, `common-platform/tests/mapping_*`, E/E baseline docs and execution records | REVIEW; local NOT_SYNCED host-only TDD; strict clean build and CTest 7/7 pass; no performance benchmark | Greedy BFS/reference path parity across sparse/dense pairs and stable ties; exact 60-step public truncation plus exact-cap/complete-exhaustion checks; exhaustive visitor preserved |
| EE-03 deterministic placement benchmark | Sisyphus-Junior (OpenCode) | 2026-12-17 23:11 KST; provenance fix 2026-12-18 00:00 KST | current worktree (`0d66168`) | `common-platform/include/ee/mapping_benchmark.hpp`, `src/mapping_benchmark.cpp`, `tools/mapping_benchmark.cpp`, benchmark tests/CMake/docs and execution records | REVIEW; local NOT_SYNCED host correctness; strict clean CTest 10/10; build-time scoped SHA/dirty and unavailable-Git handling covered; no AGX timing comparison, solver or performance claim | Runnable JSONL with shared four-function/three-scenario graph, two choices/function, matched aggregate resources, manual/two greedy/complete tiny oracle, raw metrics/timing/metadata, independent 16-assignment check and actual build provenance |
| EE-03 historical path comparison | Sisyphus-Junior (OpenCode) | 2026-12-18 00:33 KST | current worktree (`083233c`) | `common-platform/tools/mapping_path_*`, comparison tests/CMake, narrow baseline docs and execution records | REVIEW; local NOT_SYNCED host correctness; strict clean CTest 12/12; no repeated/paired performance experiment or gain claim | Verbatim `0d66168` reference behind explicit complete preflight; same-route/stable-tie/no-path/guard tests; JSONL source/config/limits/raw costs/equivalence/truncation for downstream controlled runs |
| R-03 objective-isolation fixture | Sisyphus-Junior (OpenCode) | 2026-12-18 02:14 KST | current worktree (`1811b3c`) | `common-platform/include/ee/`, fixture-only source/tools/tests/CMake, `ee-architecture/`, execution records and tracking docs | REVIEW; local NOT_SYNCED host correctness; normal CTest 16/16 and optional SciPy CTest 18/18; runtime branch work remains separate | Independent named nominal/robust evaluator, complete C++ enumeration through `validate_mapping`, optional installed SciPy 1.11.4 MILP match with gap 0.0, honest non-optimal statuses and no normal-build dependency |
| EE-03 full mapping route comparison | Sisyphus-Junior (OpenCode) | 2026-12-18 02:45 KST | current worktree (`1811b3c`) | private greedy route seam, new `common-platform/tools/mapping_greedy_*`, tests, additive CMake/docs/records | REVIEW; local NOT_SYNCED host correctness; strict clean build and CTest 19/19; concurrent objective fixture preserved; no AGX run | Same greedy placement/objective/ties/constraints with only historical-reference versus BFS route lookup changed; complete all-pairs bounded preflight; sparse/dense assignment/route/validation/objective/detailed-metric equivalence; individual wall/routing/combined validator-evaluator timing for downstream controlled run |
| R-04 general finite-route MILP | Sisyphus-Junior (OpenCode) | 2026-12-18 03:47 KST; independent-review correction continuation ending 05:20 KST | current worktree (`610c066`) | general typed MappingProblem bridge, finite endpoint-specific route candidates, SciPy MILP/oracle/tests/CMake/docs/records | REVIEW; local NOT_SYNCED host correctness; independent review blockers corrected with failing-first status/gap/incumbent and numeric-bound tests; fresh normal CTest 22/22 and optional installed-SciPy CTest 25/25 after numeric-module split; no dependency installation, performance experiment, commit, push or global-setting change | Lead review of zero-gap plus exact-objective proof gate, gap-qualified/unproven/inconsistent states, time-limit incumbent preservation, weight-independent uint64/exact-double guards and finite-route scope |
| R-01 / R-04 deterministic mapping partitions | Sisyphus-Junior (OpenCode) | 2026-12-18 07:36–07:53 KST; review corrections 08:20–08:44 and 08:53–09:00 KST | `sdv/EE-02-mapping-validator` from `8ae0cad` | size-controlled 4/8/16/32/64 fixture/provider, phase-local seeds, hashed frozen candidate artifact, separate holdout replay, CLI/tests/docs/records | REVIEW in PR #6; publication commits `a5a353d` through `0fcbecb`; same-seed and outcome-semantics review blockers corrected; prior normal CTest 25/25 and optional installed-SciPy CTest 28/28 plus focused continuation CTest 7/7; no performance run, dependency install, global setting, force push or merge | Independent GitHub review of source-seed rejection before replay, feasible/infeasible evaluated outcomes, operational provider failure exit 2, exact candidate vectors and identities; no-tuning remains policy before any AGX benchmark |
| R-04 AGX bounded scale matrix | Sisyphus-Junior (OpenCode) | 2026-12-18 10:06 KST | `sdv/EE-02-mapping-validator` at `51cb1da` | serial nominal/robust 4/8/16/32/64 SciPy MILP, 4/8 finite oracle, validated freeze and seed-303 replay; experiment/session/tracking records | REVIEW in PR #6; evidence published in `91e9f2d`; 4–32 exact in finite-candidate scope, 64 bounded with validated incumbents/nonzero gaps; seed 303 was exposed/used before this study and is reused validation, not fresh independent holdout; no install/system change/repeat/exhaustive search above 8 | Raw per-condition stdout/stderr/time/resource/status/bound/gap/incumbent, candidate artifacts, unchanged validation replay, provenance correction, environment/commands, full CTest 29/29, finite-route and single-observation limitations |
| R-05 solver/heuristic comparison | Sisyphus-Junior (OpenCode) | 2026-12-19 03:36 KST | `sdv/EE-02-mapping-validator` at `51cb1da` plus published heuristic/adapter | same-source serial 8/16/32/64 nominal/robust SciPy versus scenario-aware constructive/move/swap; frozen identities and distinct holdout | CORRECTED REVIEW in PR #6; source/adapter `54ed4ba`/`1d08794`, evidence `31449ce`; schema v2 applies the raw divisor 2,000,000 to SciPy bounds and preserves v1 derived files. Sixteen validated candidates and feasible holdout outcomes retained; chronology is operator-attested only and executed adapter preimage is unavailable. No install/global/runtime change, repeatability or broad claim | Raw records/checksums, unit audit, F=8 oracle, operator-authored commitment/reveal, explicit provenance correction, full optional-SciPy CTest 32/32 |

2026-12-18 01:08 KST continuation: EE-03 source and documentation have been committed locally. Thirty paired-order route comparisons and five placement outputs are archived under `agent-records/experiments/2026-12-18/RUN-20261218-EE03-ROUTE-PLACEMENT-RPT5/`; combined runtime/E/E source overlay CTest passed 26/26. The preceding rows preserve their session-time states. Current next steps: push scoped evidence, obtain independent review, and separate lexicographic results from future nominal/robust objectives. No generalized performance or architecture-superiority claim.

## Performance and troubleshooting workstream (initial PLANNED)
| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| PERF-01 | P0 | Profile/freeze credible baselines and select primary KPI per track | CP-03, EE-02, SW-03 | versioned benchmark, workload and baseline trace |
| PERF-02 | P0 | E/E optimization and root-cause evidence | PERF-01, EE-03 | feasibility checked, strong baseline comparison, measured/modelled distinction |
| PERF-03 | P0 | SDV runtime optimization and ablation | PERF-01, SW-04 | latency/misses and AI throughput jointly reported |
| PERF-04 | P0 | Regression, repeatability and resume evidence review | PERF-02, PERF-03 | raw runs, uncertainty, guardrails, verified or explicitly unverified claim |
| TS-TRACK | P0 | Continuous troubleshooting and failed-attempt documentation | — | issue index, reproducible symptoms, tested fixes, regression evidence |

## AGX-first mandatory/optional decisions
| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| AGX-01 | P0 | AGX environment inventory (JetPack/L4T, compiler, CUDA/TRT, power/clock modes, CAN/ethernet) | — | reproducible environment manifest, verified commands |
| AGX-02 | P0 | AGX-only multi-process virtual ECU + service baseline | AGX-01, CP-02 | fixed-seed integration traces and benchmark repeatability |
| AGX-03 | P0 | AGX-only E/E and SDV performance improvement runs | AGX-02, PERF-01 | paired baseline/proposed evidence for each track |
| EXT-01 | P2 | Optional Orin Nano physical zone gateway | AGX-02, AGX-03 | justified expansion ADR and cross-node measurements if approved |
| EXT-02 | P2 | Optional MCU/RTOS + CAN transceiver | AGX-02, AGX-03 | justified expansion ADR, isolated physical CAN/RTOS report if approved |
| EXT-03 | P2 | Optional PC scenario/CI throughput | AGX-02 | only if measurable productivity or scenario capacity benefit |

## Detailed research work packages (all PLANNED)
| ID | P | Work | Depends | Acceptance |
|---|---|---|---|---|
| R-01 | P0 | Canonical workload graph, signals, scenario config and train/holdout split | AGX-01, CP-02 | deterministic fixtures, independent semantic oracle |
| R-02 | P0 | Instrumentation: absolute releases, completion, queue, sequence, CPU/GPU metrics | R-01 | timestamp/loss accounting tests, overhead study |
| R-03 | P0 | P1 nominal and robust cost evaluator, independent feasibility validator | R-01 | tiny exhaustive oracle, invalid-input tests |
| R-04 | P0 | P1 manual, greedy, nominal/robust solver baselines | R-03 | feasible status and solver bound/time evidence |
| R-05 | P0 | P1 scenario-aware local search / optional incremental repair | R-04, R-02 | same objective/budget, held-out tests, ablation |
| R-06 | P0 | P2 periodic workload, FIFO/priority/EDF/default OS | R-01, R-02 | reproducible queue and release traces |
| R-07 | P0 | P2 interference characterization (CPU/GPU/EMC, thermal, lock/queue) | R-06 | controlled interventions and TS evidence |
| R-08 | P0 | P2 fixed-rate Pareto baseline and adaptive admission prototype | R-07 | bounded in-flight, freshness, hysteresis, guardrail tests |
| R-09 | P0 | P2 end-to-end regression/negative scenarios | R-08 | no unexplained loss, goodput/misses jointly reported |
| R-10 | P1 | Cross-track 2×2 experiment, P1 mapping × P2 policy | R-05, R-09 | interactions, no double counting |
| R-11 | P0 | Independent conclusion and reproducible portfolio review | R-05, R-09 | owner decision, counterexamples, evidence register |
| R-12 | P1 | Optional physical Nano or MCU study | AGX-03 | separate evidence and justified expansion |
Detailed acceptance, sequence and scope cuts: docs/implementation-plan.md. R-IDs refine CP/EE/SW/PERF tasks, not extra parallel work.

## Continuous documentation gate
Every AGX task must include a timestamped session record, reproducible evidence or explicit NOT_RUN/BLOCKED reason, TS/ADR links when applicable, and a handoff. See agent-records/README.md. This is an acceptance criterion for existing tasks, not an additional implementation milestone.
