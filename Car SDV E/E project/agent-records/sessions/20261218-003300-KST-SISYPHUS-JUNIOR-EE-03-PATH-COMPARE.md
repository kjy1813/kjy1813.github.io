# Session 20261218-003300-KST-SISYPHUS-JUNIOR-EE-03-PATH-COMPARE — historical path comparison harness

- Start / end (KST, UTC+09:00): 2026-12-18 00:33–00:44 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host correctness only / no AGX environment capture
- Task IDs / track: EE-03 / R-04 / P1
- Status: REVIEW
- Base commit / branch: `083233cb4c41dcf859679fc5dbcfb7914540fafd` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): `common-platform/tools/mapping_path_*`, comparison tests, CMake and narrow contract/tracking records; local NOT_SYNCED, no commit or PR
- Objective / requirement / hypothesis: preserve the original `canonical_paths` implementation from immutable `0d66168`, safely compare complete selected routes with current bounded BFS on deterministic small fixtures, and expose raw costs without a performance claim

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 00:33 | Inspected current routing, immutable source blob, tests and project rules | 0 | Original recursively materializes every simple path, stable-sorts by hop count and selects the first; current greedy uses bounded BFS |
| 00:36 | Added comparison API-shaped test before implementation and built focused target | nonzero, expected | Link failed only for undefined comparison `run`, establishing red TDD state |
| 00:39 | Added bounded preflight, verbatim historical copy, current BFS adapter, seeded fixtures and tests | 0 | Four regression checks passed: sparse equality, dense stable tie, complete no path and path-count guard |
| 00:42 | Fresh strict CMake/Ninja build and full CTest | 0 | 46 build steps; CTest 12/12 passed in 20.24 s |
| 00:43 | Exercised CLI help, one sparse correctness smoke and invalid fixture-size input | expected outcomes | Help returned 0; sparse emitted source/config/limits/cost/equivalence/truncation JSONL; invalid size returned 2 and was corrected not to emit metadata before validation |
| 00:44 | Rebuilt CLI and reran focused tests after input-boundary correction | 0 | Focused CTest 2/2 passed; invalid stdout was empty |

## Technical decisions and alternatives
The exact historical copy remains unmodified inside an explicit `reference_0d66168` namespace. A separate bounded visitor preflight counts paths and inspected links before the recursive copy can run. This adds guard overhead outside the timed historical call but avoids changing the reference algorithm. If preflight is incomplete, the original method is `NotRun`, equivalence is null and truncation is explicit. No optimizer/public mapping API changed and no solver dependency was added.

## Problems and failed attempts
The intended first build failed at link time because the implementation was absent. The first invalid-CLI smoke printed metadata before rejecting an oversized fixture; boundary validation was moved before metadata emission and the case was rerun successfully. No TS case was needed because both were local TDD/QA findings resolved in-session.

## Verification
Fresh GNU 13.3.0 strict-warning CMake/Ninja build passed. CTest passed 12/12. Focused post-fix CTest passed 2/2. CLI help, one sparse single-call correctness smoke, guard smoke through CTest and invalid input were exercised. No repeated, paired-order or AGX performance experiment was run, and observed elapsed values were not interpreted.

## Results and limitations
JSONL identifies current build source and immutable reference source, graph configuration, seed, method order, explicit limits, guard/reference/BFS raw elapsed values, selected routes, equivalence and truncation. `materialized_completed_path_count` counts retained completed path vectors only; it is not RSS, bytes or total allocation. Fixture RNG ordering is deterministic for the recorded seed. The recursive historical method remains suitable only for the harness's hard-bounded small graphs.

## Handoff and sync
Lead may review and, if accepted, run sequential repetitions with paired method order and archive a controlled experiment. Keep raw output and environment metadata; do not infer a gain from this correctness session. All changes are local NOT_SYNCED; no commit, push or merge was requested or performed.
