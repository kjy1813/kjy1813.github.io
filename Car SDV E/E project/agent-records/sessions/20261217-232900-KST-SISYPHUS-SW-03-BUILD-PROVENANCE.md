# Session 20261217-232900-KST-SISYPHUS-SW-03-BUILD-PROVENANCE

- Start / end (KST, UTC+09:00): 2026-12-17 23:29-23:39 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX host / existing workspace-local CMake toolchain
- Task IDs / track: SW-03 provenance review fix
- Status: REVIEW
- Base commit / branch: `220db5892e55e609f2076a2958aa84d8c6033cf3` / `sdv/SW-03-runtime`
- Source changes (files, commit, PR): build-provenance CMake generator, manifest rendering, integration tests and documentation under `sdv-integration/`; no commit, push or PR update
- Objective / requirement / hypothesis: prevent a binary rebuilt from edited source from retaining configure-time `source_dirty=false`, while preserving prior contention instrumentation and practical no-op incremental builds

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 23:29 | Inspected CMake/header/manifest path, current diff and project records | 0 | Git commit, dirty state and capture time were frozen by configure-time `configure_file`; contention changes were left intact. |
| 23:31 | `PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_build_provenance$' --output-on-failure` | 8, expected RED | 0/1 passed in 5.73 s. The disposable clean configure/build then source edit/incremental rebuild failed because the new manifest still lacked `"source_dirty": true`. |
| 23:34 | Repeated the exact focused CTest command after the build-edge implementation | 0, GREEN | 1/1 passed in 6.69 s; expanded clean/dirty/unknown/no-op form later passed in 13.60 s. |
| 23:35 | `"$TOOLS/usr/bin/cmake" --build /tmp/opencode/r01-runtime-provenance-build` twice with the same command-scoped environment | 0 | Strict GCC 13.3.0 build passed; unchanged second build printed `ninja: no work to do.` |
| 23:36 | `PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build --output-on-failure` | 0 | Full affected suite passed 16/16 in 14.16 s, including the preserved contention test. |
| 23:38 | `/tmp/opencode/r01-runtime-provenance-build/runtime_baseline provenance-manual 1 1 10 1 1 fifo off 10000000 10000000 --bundle-output /tmp/opencode/r01-runtime-provenance-manual` | 0 | Actual worktree binary completed one job on time. Manifest recorded commit `220db5892...6033cf3`, `source_dirty: true`, capture `2026-12-17T14:35:41Z`, build-time method, run start/end fields, and explicit source-state limitation. |

## Technical decisions and alternatives
The generated source-provenance header is now an output of a dependency-driven build command. Inputs cover the C++/header files that feed `runtime_baseline` and its common-platform dependency. A changed input refreshes Git commit, whole-repository dirty state and capture time before the final binary is linked; an unchanged tree does not regenerate the header.

Runtime Git inspection was rejected because it would describe a later worktree rather than the source represented by the binary. An always-run build target was also rejected because it would defeat no-op incremental builds. Toolchain/generator metadata remains build metadata, and manifest start/end timestamps remain run metadata.

Unavailable Git commit and dirty-state observations are JSON `null`. The implementation does not synthesize a commit. The capture method and limitation explicitly say the observation is at build time, not run time.

## Problems and failed attempts
The system `cmake` and `ninja` commands were absent. The existing workspace-local CMake 3.28.3 and Ninja 1.11.1 were used with command-scoped `PATH` and `LD_LIBRARY_PATH`; no package or system setting changed. CMake/Markdown LSPs are unavailable and clangd was previously declined, so strict `-Wall -Wextra -Werror -pedantic` compilation is the static code gate.

## Verification
- RED: disposable Git fixture configured and built clean, then appended a newline to tracked `runtime_baseline_manifest.cpp` and rebuilt incrementally; old behavior retained stale clean provenance and failed the expected dirty assertion.
- GREEN: the same fixture emitted clean `source_dirty=false`, then dirty `source_dirty=true` after incremental compilation. Both retained the fixture commit and used `CMake build-time git observation; not a runtime-tree observation`.
- UNKNOWN: a separate fixture without Git metadata emitted `"source_commit": null` and `"source_dirty": null`; no commit was invented.
- NO-OP: the integration test verified the generated-header timestamp stayed unchanged across a delayed unchanged rebuild; the outer Ninja build separately reported no work.
- Full CTest passed 16/16. This was host-only functional/build QA, not a benchmark or performance measurement.

## Results and limitations
The fix establishes fidelity for source changes that trigger compilation of the runtime binary. A repository edit made after the binary is built remains intentionally outside that binary's provenance. Dirty state is the whole repository's Git status at build observation time; it does not identify which paths differ or claim that every dirty path contributed to the executable.

## Handoff and sync
Lead should inspect the local build-provenance diff together with the already authorized contention diff before any measurement. Work remains NOT_SYNCED: no staging, commit, push, PR update, benchmark or system/device change occurred.
