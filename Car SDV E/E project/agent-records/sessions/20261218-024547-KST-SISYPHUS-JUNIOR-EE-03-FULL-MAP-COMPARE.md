# Session 20261218-024547-KST-SISYPHUS-JUNIOR-EE-03-FULL-MAP-COMPARE - full greedy route-strategy comparison

- Start / end (KST, UTC+09:00): 2026-12-18 02:45:47-03:01:06
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host-only workspace / no AGX run
- Task IDs / track: EE-03 / R-04 / P1
- Status: REVIEW
- Base commit / branch: `1811b3c` / current worktree
- Source changes (files, commit, PR): private greedy route-lookup seam, new `mapping_greedy_comparison*` library/fixture/equivalence helpers, `mapping_greedy_compare` CLI, tests, additive CMake and documentation/records; local NOT_SYNCED, no commit or PR
- Objective / requirement / hypothesis: compare historical canonical full-path routing from `0d66168` with current BFS inside otherwise identical greedy mapping calls, preserving placement order, feasibility, objective and ties. A complete bounded preflight must pass before any unbounded reference generation; truncation is never equivalence proof.

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 02:45 | `git status --short`; `git log --oneline -8`; read project rules, status, backlog, handoff and research/performance documents | 0 | Base is `1811b3c`; concurrent objective-fixture edits are uncommitted and must be preserved. `rg` is unavailable, so repository reads use the available file tools. |
| 02:50 | Configure disposable build and build `mapping_greedy_comparison_tests` before implementation | nonzero, expected | Compile failed only because `mapping_greedy_comparison.hpp` did not exist, establishing the red TDD state. |
| 02:51-02:56 | Add private route callback, all-pairs preflight, sparse/dense full-mapping fixture, exact output equivalence checks, shared timing boundaries and JSONL CLI | initial compile errors, then 0 | Strict compilation caught an incorrect const function-pointer type and ADL-ambiguous fixture call; both were corrected. A first route-construction helper was then folded into the existing `add_canonical_routes` implementation to avoid duplicate production routing logic. |
| 02:57 | Fresh strict CMake/Ninja configure and full build in `/tmp/opencode/ee03-full-map-clean-build` | 0 | GNU 13.3.0 build completed 59/59 steps; no dependency or system setting changed. |
| 02:58 | Focused path/greedy CTest then full `ctest --test-dir /tmp/opencode/ee03-full-map-clean-build --output-on-failure` | 0 | Focused 7/7 passed; full CTest passed 19/19 in 21.71 s, including the preserved concurrent objective fixture and provenance test. |
| 02:59 | `mapping_greedy_compare --fixture all --middle-nodes 5 --seed 23 --order bfs-first --max-reference-paths 100000 --max-guard-steps 10000000 --max-bfs-steps 1000000` | 0 | Sparse and dense both emitted `CandidateFound`/`Feasible`, all six equivalence booleans true, complete comparison and no truncation. Sparse reference/BFS wall-routing-validator/evaluator ns were 452646/97249/177602 and 541159/74882/203522. Dense values were 7505761/7031867/249540 and 650280/62529/276804. |
| 03:00 | Guard, help and invalid-scale CLI QA | expected outcomes | One-path dense guard returned `PathLimitReached`, historical `NotRun`, six null equivalences and truncation; `--help` returned 0; middle-node count 3 returned 2 with no comparison output. |

## Technical decisions and alternatives
The production placement loop remains single-source. Its internal path lookup is now a function pointer used in both incremental traffic scoring and final route construction. Public greedy calls still pass current bounded BFS; only the tool passes the exact historical reference wrapper. `add_canonical_routes` remains the sole final-route builder. The same route timing wrapper and final `evaluate_mapping_cost` boundary instrument both methods, so route and combined validator/evaluator timing are available without asymmetric probes. The complete reference guard visits every ordered node pair before any historical call and is excluded from mapping wall time.

## Problems and failed attempts
`rg` is not installed (exit 127), so available file search tools were used. The expected red build failed on the missing new header. The first implementation build found two type/name errors, and inspection found duplicated final-route construction; all were corrected before the clean build. C++ LSP diagnostics remain unavailable because `clangd` is not installed and installation was previously declined. No package or system setting changed.

## Verification
Fresh strict GNU 13.3.0/Ninja build completed 59 steps. Focused mapping regression CTest passed 7/7. Full normal CTest passed 19/19 in 21.71 s. The comparison unit driver covers sparse/dense graphs at four and five middle nodes, dense materialization difference, reference guard failure and BFS truncation. CLI CTest checks complete equivalence output and guard output. Manual QA exercised sparse+dense BFS-first execution, help, invalid input and guard failure.

## Results and limitations
Complete cases compare candidate status, exact assignment/route vectors, validation reports, all four existing lexicographic cost components and every detailed evaluator metric. The manual dense five-middle-node smoke materialized 1,300 completed reference paths across 12 lookups versus 12 BFS paths, but its one-shot host times are not a controlled result. Historical inspected-link steps are unavailable and emitted as null. Guard traversal is extra safety work outside mapping wall time; materialized-path count is neither bytes nor RSS. Host-only correctness was established. No AGX benchmark, dependency install, runtime-worktree mutation, performance-gain claim, commit, push or merge.

## Handoff and sync
REVIEW / NOT_SYNCED. Lead should review the route-only seam and output contract, then commit before running the requested controlled paired AGX experiment. Preserve the concurrent objective fixture edits. AGX repetitions, environment/power/clock capture, paired-order statistics and any performance conclusion remain downstream work.
