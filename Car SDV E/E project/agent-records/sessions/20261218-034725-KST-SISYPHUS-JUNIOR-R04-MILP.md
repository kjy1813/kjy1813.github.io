# Session 20261218-034725-KST-SISYPHUS-JUNIOR-R04-MILP — general finite-route mapping MILP

- Start / end (KST, UTC+09:00): 2026-12-18 03:47:25–04:14:52 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / aarch64 host; no new environment ID
- Task IDs / track: R-04 / EE-03 / P1
- Status: REVIEW
- Base commit / branch: `610c0666a868e430238d416190710a07d0cc2acf` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): local NOT_SYNCED; no commit, push, merge or PR requested
- Objective: extend the fixed SciPy fixture to arbitrary small typed `MappingProblem` instances while preserving exact validator semantics, finite-route proof scope, solver status/bound/gap/incumbent fields and the existing lexicographic objective.

## TDD and implementation evidence

| Action | Exit / observed result |
|---|---|
| Failing-first strict C++ compile | nonzero as intended: `ee/mapping_solver.hpp` did not exist |
| Failing-first Python test | nonzero as intended: `mapping_milp_model` did not exist |
| Focused strict C++ driver after implementation | 15/15 checks passed: objectives, exact fractional rates, all hard constraints, finite-scope no-route result, cap, overflow rejection, bridge and validator round-trip |
| Python status/bridge driver | 5/5 passed, including a synthetic status-1 result retaining lower bound `6.5`, gap `0.0767045454545454` and a C++-validated incumbent |
| Installed-SciPy integration driver | 6/6 passed: nominal, robust, constrained, finite-scope infeasible, unavailable solver and capped oracle |
| Python no-excuse audit / byte compilation | zero violations; compilation passed |
| Fresh normal strict build and CTest | 22/22 passed in 22.97 s with optional SciPy integration disabled |
| Optional installed-SciPy strict build and CTest | 25/25 passed in 26.60 s |

No performance benchmark was run. CTest elapsed values are test-run metadata, not solver performance evidence.

## Model and result contract

The public `mapping_solver.hpp` input owns a typed `MappingProblem`, one ordered finite route set per edge and caller-specified scenario weights, CPU/traffic weights and fixed scales. The C++ input gate invokes the existing model validator, validates simple directed endpoint routes and rejects zero scales, malformed configuration, uint64 overflow or coefficients above the exact IEEE-754 integer range.

The Python MILP models exact-one assignment, hardware/interface/I/O/deadline eligibility, every scenario CPU capacity, RAM, all three relation kinds, route endpoint consistency and every scenario/link capacity. CPU microcores, payload bytes/s and peak ppm use exact ceiling formulas. The weighted objective remains an exact integer rational; SciPy receives integer coefficients divided by a reported GCD.

Every incumbent returns only node and route indices to `mapping_solver_bridge`, which reconstructs a `FunctionMapping`, calls `validate_mapping` and independently computes the exact C++ objective. Binary decoding tolerance is used only to identify integral indices. The old `MappingCost` and `mapping_cost_less` APIs were not modified.

## Observed correctness results

- Tradeoff nominal: status 0, X→n2, peaks `[500000,450000,900000]`, routed traffic `[2,2,8]`, exact objective `1862000000/300000000`; reduced solver objective/bound `1862000.0`, gap `0.0`.
- Tradeoff robust: status 0, X→n1, peaks `[700000,650000,600000]`, routed traffic `[2,2,8]`, exact objective `2112000000/300000000`; reduced solver objective/bound `704000.0`, gap `0.0`.
- Constraint topology: status 0, peaks `[357143,1000000]`, traffic `[5,13]`, exact objective `2018000000/200000000`, exact capped-oracle match and C++ feasible.
- Hard-infeasible topology: SciPy status 2, no incumbent, lower bound/gap null; complete C++ oracle reports only `no_feasible_within_candidates`, with `global_claim=false`.
- `python3 -S` reports `solver_unavailable` and exits 77. The one-assignment/one-route oracle cap reports `search_limit_reached`, incomplete, with no optimality/infeasibility claim.

## Files

- Public/core: `include/ee/mapping_solver.hpp`, `src/mapping_solver_{input,numeric,objective,candidate,oracle,bridge,json_model}.cpp` and two private headers.
- Solver/CLI: `tools/mapping_milp.py`, `mapping_milp_{model,constraints,matrix,solver}.py`, `mapping_solver_bridge.cpp`, and fixture source/header.
- Tests/build: `tests/mapping_solver_*`, `tests/test_mapping_milp*.py`, `common-platform/CMakeLists.txt`.
- Documentation/records: `ee-architecture/GENERAL-MAPPING-MILP.md`, objective/baseline/research docs, common-platform README/system design, STATUS/BACKLOG/log/session index/handoff.

## Limits and handoff

Optimality and infeasibility apply only to supplied finite endpoint-route candidates. Omitted routes, protocol overhead, latency/schedulability, physical failure domains, large coefficients above the exact-double gate, general JSON model loading and scalable solve behavior are unsupported. Synthetic fixture correctness does not establish calibrated AGX cost, solver performance, physical-network behavior, optimization improvement or architecture superiority.

C++ and Python LSP diagnostics were attempted; `clangd` and `basedpyright` are not installed and prior installation was declined. Strict compiler warnings, the Python rule audit, byte compilation, direct CLI QA and CTest are the available verification. Lead should review objective/scaling and provider contracts before commit/push.

## Independent-review correction continuation (ending 2026-12-18 05:20 KST)

An independent read-only review found four blockers. Failing-first Python tests exposed the missing exact-proof seam for positive-gap status 0, status 0 without an incumbent, status 2 with a feasible incumbent and a SciPy/C++ objective mismatch. Failing-first C++ tests produced three targeted failures: zero CPU weight hid weighted-peak overflow, zero traffic weight hid `Q*C*T` denominator overflow, and link traffic `2^53+1` bypassed the hard-coefficient gate when traffic weight was zero.

The result state machine now preserves raw SciPy status separately and claims exact candidate-route optimality only for a C++-validated incumbent with `mip_gap == 0.0` and exact equality between the integral reduced SciPy objective and C++ numerator divided by the reported GCD. Positive-gap, unproven and inconsistent outcomes are explicit; status-1 incumbents remain available. C++ validation now bounds weighted-CPU intermediates, the exact denominator and link-traffic coefficients independently of objective weights. The finite oracle propagates unsupported numeric evaluation instead of converting it into infeasibility.

Numeric validation was split from the oversized input/configuration validator into `mapping_solver_numeric.cpp`; the two implementation files are 111 and 164 pure lines and expose no new public API. Fresh command-scoped workspace-local builds after that split passed normal CTest 22/22 and SciPy-enabled CTest 25/25. The corrected focused drivers pass 18 C++ checks, 10 Python status/proof checks and 6 installed-SciPy integration checks. Direct nominal and robust CLI runs both report `optimal_within_candidate_routes`, `exact_optimality_proven=true`, gap `0.0`, matching C++ objectives and `global_claim=false`. Byte compilation and the seven-file Python no-excuse audit pass. No dependency installation, system change, standalone performance experiment, commit, push or merge occurred; CTest's existing correctness targets were run as part of the required full suites.
