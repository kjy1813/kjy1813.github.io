# Session 20261218-061008-KST-SISYPHUS-SW-03-BATCH-ADMISSION — exact-release batch admission

- Start / end (KST, UTC+09:00): 2026-12-18 06:10:08–06:21:18 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX host / existing workspace-local CMake toolchain
- Task IDs / track: SW-03 / R-02 / R-06
- Status: REVIEW
- Base commit / branch: `6ad25b5fc75b9a87d331d66e41ffef1277a9b58e` / `sdv/SW-03-runtime`
- Source changes (files, commit, PR): runtime API/implementation, batch and CLI tests, runner/config/manifest mode, README and tracking records; uncommitted, PR #5 unchanged remotely
- Objective / requirement / hypothesis: compare the existing per-job admission path with an opt-in one-lock transaction for requests having exactly equal scheduled releases, without waiting for unknown future arrivals or changing per-item accounting semantics.

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 06:10 | Recorded active claim in `BACKLOG.md` at base `6ad25b5` | 0 | Reserved only batch-admission source/tests/records; no benchmark or system change. |
| 06:11 | Read runtime, runner, tests, research/performance constraints, previous handoff and evidence conventions | 0 | Existing scalar dispatch notified workers after every enqueue; sorted equal-release plans were still dispatched one at a time. |
| 06:14 | Added batch contract test and built `runtime_batch_tests` before adding the API | 1, expected RED | Strict compile failed because `BatchDispatchItem` and `dispatch_same_release_batch` did not exist. |
| 06:15 | Added shared locked admission implementation and reran the direct batch test | 0 | All 14 checks passed after correcting the TTL fixture to use the valid exclusive boundary `release < ttl == actual_release`. |
| 06:16 | Added CLI/config/manifest admission-mode test before parser support | 8, expected RED | Focused CTest failed 0/1 because `--admission-mode same-release-batch` was rejected with usage text. |
| 06:17 | Added CLI mode, grouped release runner path, hashed config/manifest recording and README limits; ran focused CTest | 0; 2/2 pass | Runtime batch and admission-mode bundle/hash tests passed. |
| 06:18 | Full workspace-local strict build and CTest | 0; 18/18 pass | Existing scalar runtime, provenance, CLI and common-platform tests remained green. |
| 06:18 | Manual CLI help, invalid mode, one-job default and three-job exact-release EDF batch functional checks | expected outcomes | Help lists the mode; invalid mode is rejected; default/batch bundles record `per-job`/`same-release-batch` in config and manifest with SHA-256. Three batch rows retain separate actual-release samples. |
| 06:19 | `git diff --check`, status and diagnostics attempts | 0 / unavailable diagnostics | Whitespace check passed. clangd was previously declined; CMake/Markdown LSPs are not configured, so strict warning-as-error compilation is the static gate. |
| 06:21 | Final evidence-tree integrity and worktree status check | 0 | Previous experiment directory has no diff; scoped source/tests/records remain uncommitted and NOT_SYNCED. |

## Technical decisions and alternatives
`dispatch_same_release_batch` accepts ordered items with per-item service IDs and returns one `DispatchResult` per item. It rejects a mixed `release.release_ns` group before taking admission side effects, then holds the existing runtime mutex while every equal-release item follows the same locked service/identity/capacity/TTL/queue/trace path. Queue-full and other item outcomes remain explicit and ordered rather than converting the API to all-or-nothing capacity admission. Workers are notified only after the complete group has been processed.

The runner defaults to `per-job`. `same-release-batch` sleeps only until the current known release timestamp, samples each item separately, submits the exact-equality group, and then advances. It does not hold the runtime lock while sleeping and does not wait to discover unrelated asynchronous releases. A second staging queue or time-window coalescer was rejected because either would change established queue semantics or introduce waiting outside the exact scheduled plan.

## Problems and failed attempts
The first TTL boundary fixture used `ttl_expiry_ns == release_ns`, which is structurally invalid under the existing contract and therefore returned `InvalidRequest` rather than `Expired`. The fixture was corrected to `ttl_expiry_ns == actual_release_ns == release_ns + 1`, preserving the intended exclusive TTL-boundary check. No production fallback or compatibility shim was added.

## Verification
- Expected RED: strict target build failed on the absent batch API.
- Expected RED: focused admission-mode CTest failed because the absent CLI flag was rejected.
- GREEN: direct `runtime_batch_tests` passed all 14 printed checks.
- GREEN: focused CTest passed 2/2 (`runtime_batch_tests`, `runtime_baseline_admission_mode`).
- GREEN: full strict build completed under GCC 13.3.0 with `-Wall -Wextra -Werror -pedantic`; full CTest passed 18/18 in 27.48 s.
- Manual CLI QA exercised help, bad mode, default mode and same-release batch mode. This was minimal functional use, not a performance experiment; temporary bundles are not project evidence runs.
- Diagnostics were attempted for every changed source/document surface. clangd is not installed and was previously declined; no CMake or Markdown LSP is configured.

## Results and limitations
The tests establish atomic visibility of an admitted equal-release group to an idle worker, EDF earliest-deadline selection when all items fit, mixed-release no-admission rejection, deterministic per-item invalid/duplicate/TTL/queue-full/unknown-service results, exact trace-loss accounting, and one terminal record per admitted identity. The selected mode is included in hashed normalized configuration and directly in the manifest.

This is host functional correctness for an in-process queue. It makes no production safety, hard-real-time, scheduler-ranking, latency-improvement, physical CAN/HIL or asynchronous arrival-coalescing claim. No AGX performance workload, SIG/CAN/kernel/power change, package install, commit, push or merge occurred. Previous experiment evidence was not edited.

## Handoff and sync
Lead should inspect the uncommitted source/test/record delta, then commit it before any separately planned fair paired AGX run. Status is NOT_SYNCED; PR #5 and remote refs were not changed. Downstream comparison must use the recorded admission mode and preserve equal workload/configuration controls.
