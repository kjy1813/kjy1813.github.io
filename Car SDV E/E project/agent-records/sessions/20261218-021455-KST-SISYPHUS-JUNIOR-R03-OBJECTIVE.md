# Session 20261218-021455-KST-SISYPHUS-JUNIOR-R03-OBJECTIVE — nominal/robust objective isolation

- Start / end (KST, UTC+09:00): 2026-12-18 02:14:55–02:28:58 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / aarch64 host; no new environment ID
- Task IDs / track: R-03 / R-04 / EE-03 / P1
- Status: REVIEW
- Base commit / branch: `1811b3ce594f3aeb9466bf00a0012fc62aae76e6` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): local NOT_SYNCED; no commit or PR requested
- Objective / requirement / hypothesis: isolate equal-weight mean scenario peak from worst-scenario peak on the owner-supplied A/B/X synthetic fixture, cross-check complete C++ enumeration against optional installed SciPy MILP, and preserve the existing validator/evaluator/comparator/oracle semantics.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 02:14 | Read AGENTS, STATUS, BACKLOG, handoff, CP-02/system/P1 design and baseline contract; checked Git state | 0 | clean branch at exact base `1811b3c`; R-03 claim added before code work |
| 02:18 | Failing-first C++ target build | nonzero, expected | failed specifically because `ee/mapping_objective_fixture.hpp` did not exist |
| 02:18 | Failing-first Python status test | nonzero, expected | failed specifically because `mapping_objective_milp.py` did not exist |
| 02:18 | First local CMake launch | nonzero | workspace-local CMake required command-scoped `LD_LIBRARY_PATH`; next attempt also required explicit workspace-local Ninja path; no package or persistent setting changed |
| 02:20 | Targeted strict C++ build and direct objective fixture driver | 0 | 12/12 checks passed, including exact vectors, complete two-assignment enumeration, invalid/infeasible rejection, and unchanged legacy comparator behavior |
| 02:24 | Optional SciPy-enabled full build and CTest | 0 | 18/18 passed, including status mapping, unavailable-solver behavior, nominal MILP and robust MILP |
| 02:25 | Direct C++ CLI | 0 | nominal: X ECU2, peaks `[500000,450000,900000]`, sum `1850000`, mean `616666.67`, worst `900000`; robust: X ECU1, peaks `[700000,650000,600000]`, sum `1950000`, mean `650000.00`, worst `700000` |
| 02:25 | Direct optional SciPy comparisons | 0 | both `scipy_status=0`, `mip_gap=0.0`, `cpp_validation_status=feasible`, `comparison_match=true`; nominal selected ECU2 and robust ECU1 with the same vectors |
| 02:25 | CLI help and invalid candidate | 0 / 1 | help rendered; unknown X node returned `invalid_mapping` and null metrics rather than an optimal result |
| 02:27 | Fresh normal configuration with optional SciPy tests disabled | 0 | strict full build succeeded; CTest 16/16 passed without requiring SciPy in the C++ build/test path |

## Technical decisions and alternatives

The named fixture API is separate from `evaluate_mapping_cost`, `mapping_cost_less`, and `exhaustive_mapping_oracle`. Nominal comparison uses exact scenario-peak sum then worst peak; robust comparison uses worst peak then sum. Exact equality retains the first canonical allowed-node assignment. This makes mean comparison exact without floating-point ordering while still printing the requested mean.

The C++ fixture enumerates the full two-assignment space without a cap and runs every candidate through the existing `validate_mapping`. The Python model uses six binary placement decisions, exact-one assignment, allowed-node bounds, identical scenario/node CPU capacities, peak epigraphs and the same explicit tie order. A SciPy candidate is accepted only after the narrow C++ CLI reconstructs it and the actual validator plus independent C++ fixture evaluator match its metrics.

No JSON solver input was added. This avoids a new schema boundary. The only bridge input is the X node CLI token; unknown values are rejected by `validate_mapping`.

## Problems and failed attempts

The first CMake call could not load workspace-local `librhash.so.0`; the next found no Ninja. Both were environment lookup failures, not source failures. Commands were retried with command-scoped paths already used by this project. No installation or global setting changed.

The Python script initially reached 251 pure LOC, one over the project coding rule. Behavior-preserving simplification and exhaustive status handling reduced the final script to 248 pure LOC. Tests were rerun after each change.

## Verification

- Platform/toolchain: aarch64; GCC/G++ 13.3.0; workspace-local CMake/CTest 3.28.3 and Ninja 1.11.1; Python 3.12.3; NumPy 1.26.4; SciPy 1.11.4.
- Normal build: `/tmp/opencode/objective-fixture-clean-build`, optional SciPy CTest option OFF, strict compile succeeded, CTest 16/16 passed in 21.44 s.
- Optional comparison build: `/tmp/opencode/objective-fixture-red-build`, `ZONALSDV_ENABLE_SCIPY_MILP_TESTS=ON`, CTest 18/18 passed in 22.88 s.
- SciPy nominal JSON: status 0, gap 0.0, X `ecu-2`, peaks `[500000,450000,900000]`, sum 1850000, mean 616666.67, worst 900000, C++ feasible, match true.
- SciPy robust JSON: status 0, gap 0.0, X `ecu-1`, peaks `[700000,650000,600000]`, sum 1950000, mean 650000.0, worst 700000, C++ feasible, match true.
- Status tests assert SciPy 1 is limit, 2 infeasible, 3 unbounded, 4/other unknown; `python3 -S` proves missing solver yields `solver_unavailable` and exit 77. No non-optimal status is relabeled optimal or infeasible.
- C++ and Python LSP diagnostics were attempted. `clangd` and `basedpyright` are not installed and prior installation was declined; strict compiler, Python byte-compilation, direct tests and CTest provide the available static/runtime checks.

## Results and limitations

Changed implementation/test files: `common-platform/include/ee/mapping_objective_fixture.hpp`, `src/mapping_objective_fixture.cpp`, `tools/mapping_objective_fixture.cpp`, `tests/mapping_objective_fixture_tests.cpp`, `tests/mapping_objective_milp.py`, `tests/test_mapping_objective_milp.py`, and `CMakeLists.txt`. Documentation/records changed: `ee-architecture/OBJECTIVE-ISOLATION-FIXTURE.md`, `MAPPING-BASELINES.md`, `RESEARCH-DESIGN.md`, `BACKLOG.md`, `STATUS.md`, `log.md`, session index, and latest handoff.

This establishes reproducible host correctness only for the fixed two-node, CPU-only, zero-RAM-load, zero-communication fixture. It does not implement general topology, route, link, separation, affinity, latency, schedulability, or full MILP solver support. SciPy uses bundled HiGHS, but the exact installed HiGHS version is unknown. No benchmark, AGX-calibrated cost, physical network result, performance improvement, solver-performance claim, commit, push, merge, or PR was produced.

## Handoff and sync

Local changes are NOT_SYNCED. The lead should review the objective/tie semantics, narrow solver scope, and source before deciding whether to commit or publish. Existing runtime branch work was not touched. No user approval to push, merge, or open a PR is inferred.
