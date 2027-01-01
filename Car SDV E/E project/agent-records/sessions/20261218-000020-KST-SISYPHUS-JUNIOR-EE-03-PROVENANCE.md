# Session 20261218-000020-KST-SISYPHUS-JUNIOR-EE-03-PROVENANCE - benchmark build provenance

- Start / end (KST, UTC+09:00): 2026-12-17 23:50-2026-12-18 00:00 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host-only / no new environment snapshot
- Task IDs / track: EE-03 / benchmark reproducibility
- Status: REVIEW
- Base commit / branch: `0d66168d8acc9e0388e8987b454da70905ad1b87` / current worktree
- Source changes (files, commit, PR): focused CMake generator, CLI metadata, disposable regression and benchmark documentation; local changes are NOT_SYNCED, with no commit, push or merge
- Objective / requirement / hypothesis: replace configure-time Git attribution that can remain stale after an incremental compile/relink with attribution captured immediately before the benchmark target build

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 23:50-23:53 | Inspected collaboration records, current dirty worktree, benchmark CMake wiring and CLI metadata | success | `git rev-parse` and `git status` ran only during CMake configure and were frozen in a compile definition |
| 23:53-23:55 | Built a clean disposable Git copy under `/tmp/opencode`, edited `tools/mapping_benchmark.cpp`, rebuilt without configuring, then required a `-dirty` suffix | expected failure | The source recompiled and executable relinked, but metadata retained the original clean SHA |
| 23:55-23:57 | Added `mapping_benchmark_provenance` and ran `ctest --test-dir /tmp/opencode/ee03-provenance-red-build -R '^mapping_benchmark_provenance$' --output-on-failure` | exit 8, expected red | Expected `eb213b03...-dirty` after an incremental source edit but received clean `eb213b03...` |
| 23:57-23:59 | Added build-time generated revision header and reran the same focused CTest command | exit 0 | One test passed; fixture covered initial clean SHA, incremental source dirty, commit after configure with new clean SHA, tracked CMake dirty and unavailable Git as `unknown` |
| 23:59 | Fresh configure and full strict build under `/tmp/opencode/ee03-provenance-green-build` | exit 0 | GNU 13.3.0/Ninja completed 39/39 steps; provenance generation ran before benchmark compilation |
| 23:59-00:00 | Full CTest and manual first-record JSON parsing | exit 0 | CTest passed 10/10; metadata reported `0d66168...-dirty`, `source_revision_capture=build-time` and `source_revision_scope=common-platform source tree` |

## Technical decisions and alternatives
- A custom target runs the Git queries before each `mapping_benchmark` target build. It writes a generated header through `cmake -E copy_if_different`, so unchanged provenance does not force recompilation while SHA or dirty-state changes recompile and relink the CLI.
- A revision is trusted only when both `rev-parse` and scoped `status` succeed. Missing Git, a repository without `HEAD`, or either failed query produces `unknown` rather than a false clean claim.
- Dirty scope remains the `common-platform` source tree because those are the benchmark build inputs. CLI fields and documentation disclose that files elsewhere in the repository are outside the dirty-state claim.

## Problems and failed attempts
- The failing-first integration test reproduced the reported stale clean SHA and was retained as the regression. Its temporary repository uses command-scoped `git -c user.name=... -c user.email=... commit`; no existing Git identity configuration was read or changed.
- Context7 documentation lookup was unavailable because the service quota was exceeded. Installed CMake 3.28.3 behavior was verified through the actual disposable integration fixture instead.
- C++ LSP remains unavailable because `clangd` is not installed and installation was previously declined. CMake and Markdown have no configured LSP; strict compilation, CTest and `git diff --check` were used instead.

## Verification
- Red: focused provenance CTest failed 0/1 with clean SHA after an incremental source edit.
- Green: the identical focused command passed 1/1 in 21.94 s after the fix.
- Fresh full build: 39/39 steps passed with `-Wall -Wextra -Werror -pedantic`.
- Fresh full CTest: 10/10 passed in 21.14 s, including all prior E/E tests and the new source-control fixture.
- Manual CLI QA: the first JSON record parsed successfully and exposed the current dirty SHA, build-time capture and source-tree scope.
- `git diff --check` passed. No AGX performance benchmark, timing comparison, solver, physical-network test or package/system change was performed.

## Results and limitations
- Benchmark provenance now follows actual incremental compilation/relink state instead of configuration time.
- `-dirty` includes tracked, staged and untracked changes under `common-platform`; repository files outside that subtree are deliberately excluded and identified by `source_revision_scope`.
- The regression requires Git to construct its disposable fixture and is registered only when Git is available. Production benchmark builds remain supported without Git and emit `unknown`.

## Handoff and sync
- Review the generated-header dependency and disposable regression, then publish only with the surrounding uncommitted EE-03 work if approved.
- Status: NOT_SYNCED. No commit, push, merge or PR action was requested or performed.
