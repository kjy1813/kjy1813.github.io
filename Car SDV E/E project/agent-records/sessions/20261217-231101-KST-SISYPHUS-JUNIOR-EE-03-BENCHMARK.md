# Session 20261217-231101-KST-SISYPHUS-JUNIOR-EE-03-BENCHMARK - deterministic placement benchmark fixture

- Start / end (KST, UTC+09:00): 2026-12-17 23:11:01 / 2026-12-17 23:27:14
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / local AGX-host workspace / existing sanitized environment records
- Task IDs / track: EE-03 / R-03 / R-04 / EXP-C0 / EXP-E1 / P1
- Status: REVIEW
- Base commit / branch: `0d66168` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): additive benchmark header/source/tool/test, CMake wiring and benchmark contract/docs; local changes are NOT_SYNCED, with no commit, push or merge
- Objective / requirement / hypothesis: replace the forced one-node architecture check with a small runnable host-correctness fixture that preserves shared graph semantics, exposes real placement choices under matched aggregate resources and compares manual/two greedy candidates with a complete independently checked oracle

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 23:11 | Read collaboration/status/backlog/handoff/research/performance records, public mapping APIs, validator/evaluator/baselines, fixtures, tools and current uncommitted diff | success | Confirmed the existing eight-function architecture fixtures force one allowed node per function and cannot exercise placement choice |
| 23:12-23:17 | Added `ee03-small-placement-v1`, runner API and `mapping_benchmark` JSONL CLI | success | Three topology variants share four functions/three scenarios; every function has two choices; each variant has five nodes, 4,000,000 microcores, 1,000 RAM bytes, eight directed links and 1,600,000 aggregate link bytes/s |
| 23:17-23:20 | Added CMake benchmark/API/CLI tests and an independent 16-assignment tree-route enumerator | initial red, then success | First direct test had eight PASS and one FAIL because it incorrectly required all assignments feasible; runtime inspection showed feasible counts 16/15/16 while mappings/costs matched. The assertion now requires multiple feasible choices and still requires all 16 assignments/routes to be searched |
| 23:20-23:22 | Fresh workspace-local CMake/Ninja configure/build and CTest under `/tmp/opencode/ee03-benchmark-clean-build` | success | GNU 13.3.0 strict-warning build completed 38 steps; CTest passed 9/9 in 0.13 s |
| 23:22-23:23 | Ran CLI twice through Python standard-library JSON parsing; exercised `--help` and invalid argument | success | 772 valid records/run; all fields except raw elapsed time matched exactly; invalid argument returned 2; help returned 0 |
| 23:23 | `git diff --check`; attempted C++/Markdown diagnostics | success / unavailable | Whitespace check passed; `clangd` remains unavailable after prior declined install, and no Markdown LSP is configured |

## Technical decisions and alternatives
- The shared function graph is camera capture to object fusion, then fusion to motion control and event logging. `steady`, `perception-burst` and `logging-burst` change execution periods/costs and traffic rates without changing function or edge identity.
- Distributed is a five-peer bidirectional chain, Domain is four leaves around one hub, and Zonal is a three-leaf dual-central tree. Their degree structures differ while total modeled CPU, RAM, directed-link count and aggregate link capacity are equal.
- The fixture has no RNG and emits `seed=null` and `rng=null`. It reports a fixed lexicographic objective in the existing order, with `objective_weights=null`; it does not relabel that objective nominal, robust or weighted.
- The CLI emits raw `steady_clock` elapsed nanoseconds so each run is auditable, but output explicitly says they are single-call host observations and not a timing comparison. Determinism checks exclude only `elapsed_ns`.
- Trees give one simple route per endpoint pair. The oracle bounds are 16 assignments, 16 routes and 1,000,000 link inspections; greedy gets 100,000 inspections. The independent test constructs routes separately and evaluates every assignment without using the exhaustive implementation.

## Problems and failed attempts
- The first independent-oracle assertion expected 16 feasible assignments. Runtime output established that the Domain all-hub assignment exceeds the matched node capacity, so 15 are feasible while all 16 are still completely evaluated. No production algorithm changed; the test now distinguishes search completeness from feasible-candidate count.
- C++ and Markdown LSP diagnostics remain unavailable. No package, language server or persistent setting was installed or changed.

## Verification
- Fresh configure/build: workspace-local CMake 3.28.3 and Ninja 1.11.1, GNU 13.3.0, C++17, `-Wall -Wextra -Werror -pedantic`; 38/38 build steps passed.
- Full CTest: 9/9 passed, including existing workload, validator, evaluator, baseline, search-budget and canonical-path tests plus `mapping_benchmark_tests` and CLI smoke.
- Focused benchmark driver: nine PASS checks covering shared graph/two choices, matched resources, distinct topology structures, candidate validation, alternate communication-aware placements, deterministic known raw metrics and independent complete oracle agreement.
- Manual CLI QA: 772 valid JSONL records, 12/12 `CandidateFound` and `Feasible`. Each oracle reported 16 assignments, 16 routes and both spaces complete. Two runs matched after excluding observed `elapsed_ns`.
- The CLI emitted one raw elapsed field per call as required, but no timing aggregation, ranking or comparison was performed. These single observations have no warmup/control/repetition interpretation and are not performance evidence.
- No AGX controlled benchmark, solver gap, calibrated execution cost, physical network or independent failure-domain test was run.

## Results and limitations
- Actual Domain and Zonal communication-aware assignments differ from their capacity-aware/oracle placements, proving the fixture presents algorithmic choices instead of forced affinity.
- Oracle objective vectors were Distributed `(550000,320000,500000,66500)`, Domain `(550000,320000,500000,53167)` and Zonal `(550000,320000,500000,53167)` in the documented ppm order. These are code-configured synthetic model outputs, not optimization gains or topology rankings.
- Aggregate resources are matched, but topology connectivity and allowed-node identities intentionally differ. Payload-only link accounting, synthetic tiny RAM units and logical failure labels remain explicit caveats.
- The source revision emitted by the fresh CLI was `0d66168d8acc9e0388e8987b454da70905ad1b87-dirty`, accurately marking the uncommitted worktree. Runtime metadata includes sanitized system, kernel release and machine fields but not the host name.

## Handoff and sync
- Review `mapping_benchmark.cpp`, `mapping_benchmark_tests.cpp`, CLI JSONL metadata/metric records and the fixture caveats together. Do not compare the raw elapsed fields or claim architecture superiority.
- Local state at session end was NOT_SYNCED. The delegated assignment deferred commit and push to the lead; no merge, package install, system setting or AGX timing comparison was performed.
