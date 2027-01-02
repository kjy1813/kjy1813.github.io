# Session 20261214-204700-KST-SISYPHUS-SW-03-PROVENANCE — runtime provenance bundles

- Start / end (KST, UTC+09:00): 2026-12-14 20:47; resumed after interruption; completed 2026-12-17 21:56
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX Orin host / no new environment snapshot
- Task IDs / track: SW-03 / SW
- Status: REVIEW
- Base commit / branch: `e03d332c96f5a7e5e5d5ee20e6506b79190d00ce` / `sdv/SW-03-runtime`
- Source changes: runtime baseline CLI/provenance/file/manifest sources, CMake/CTest, schema/docs/tracking; uncommitted and NOT_SYNCED
- Objective: preserve a durable complete pre-run record, finalize normal PASS/FAIL with checksums and trace loss, and retain RUNNING metadata after interruption without executing an AGX performance benchmark

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 2026-12-14 | Added bundle lifecycle tests before implementation | expected failure | Initial bundle tests failed because the CLI had no bundle option or manifest retention. |
| 2026-12-14 | Workspace-local CMake configure/build and focused CTest | pass | Initial RUNNING/PASS/FAIL, non-overwrite, argv escaping and checksum paths implemented and tested. |
| 2026-12-17 | Added real child-process interruption test | pass | Test launches the CLI, observes the durable manifest, sends `SIGKILL`, and verifies status remains RUNNING with null exit/end and pending trace state. |
| 2026-12-17 | Five read-only goal/QA/code/security/context audits | mixed first pass | QA passed; code/security/context lanes found result fsync, symlink/path, private-mode, config-hash, trace-loss and schema-alignment gaps. Confirmed implementation findings were fixed. |
| 2026-12-17 | `cmake -S . -B /tmp/sdv-runtime-build -G Ninja -DCMAKE_BUILD_TYPE=Debug` and `cmake --build ... --parallel` | 0 | GCC 13.3.0 strict-warning C++17 build completed. Workspace-local CMake/Ninja and command-scoped library path only; no machine changes. |
| 2026-12-17 | Focused provenance CTest | 5/5 pass | Success, normal failure, symlink rejection, JSON/argv provenance and actual interruption passed. |
| 2026-12-17 | Full `ctest --test-dir /tmp/sdv-runtime-build --output-on-failure` | 14/14 pass | All runtime, signal, CLI, provenance and common-platform tests passed in 0.30 s. |
| 2026-12-17 | Minimal one-job CLI success with EDF/tracing/seed 42 | 0 | PASS manifest; config SHA-256 `c637e176...b69f1`; result SHA-256 `18ad9088...8551`; trace events 3, trace loss 0. Functional smoke only, not a benchmark. |
| 2026-12-17 | Output-open failure CLI path | 2 | FAIL manifest retained exit 2, failure reason, config/result checksums and trace state NOT_STARTED. |
| 2026-12-17 | JSON parse, `sha256sum`, file modes, old-run diff/hash audit | pass | Generated JSON parsed; recorded hashes matched; bundle mode 0700 and files 0600; prior negative run had no diff and its seven hashes were unchanged. |

## Technical decisions and alternatives
- Commit/dirty provenance is generated at CMake configure time with an explicit timestamp and label; it is not represented as a runtime-tree observation.
- `config.json` is atomically written/fsynced and hashed before the RUNNING manifest. Results are written through a descriptor-backed stream, fsynced, then hashed through the fixed `/usr/bin/sha256sum` executable using an already-open regular-file descriptor and no shell.
- Exact argv is retained as JSON-safe text and byte-exact hexadecimal. Explicit paths remain staging evidence and require publication review.
- Power mode, thermal summary and clock uncertainty remain `UNKNOWN`; no unsafe or platform-assuming telemetry command was added.

## Problems and failed attempts
- Initial tests failed as intended before implementation. A resumed red run failed 0/3 after requirements for config SHA-256 and trace loss were added; implementation then made them pass.
- Audit found a dangling `string_view` in final end-time rendering; direct manifest inspection exposed the malformed value, ownership was corrected, and regression coverage was added.
- `clangd` and a CMake language server are unavailable; LSP diagnostics were attempted for all changed C++ files and could not run. Strict compiler warnings provide the available static gate.

## Verification
- Full CTest: 14/14 passed. Focused provenance/security lifecycle: 5/5 passed.
- Direct CLI: help; invalid-argument rejection; one-job success; normal output-open failure; JSON parse; independent SHA-256 comparison; private-mode check.
- No AGX performance benchmark, controlled experiment, package installation, persistent setting change, commit, push or merge occurred.
- The prior 200/200-late negative run was not reproduced or modified.

## Results and limitations
- Valid executions now preserve exact invocation, normalized config and hash, run times, configure-time source/build provenance, runtime OS/kernel/affinity/clock resolution, workload/scheduler/seed/trace settings, output paths and checksums.
- Lifecycle is RUNNING before output/work launch, PASS or FAIL on normal completion, and retained RUNNING on `SIGKILL`.
- Residual limitation: parent-directory replacement by another process with the same user identity is outside this CLI's isolation boundary. Generated paths/argv may contain private context and must be sanitized before publication.

## Handoff and sync
- Lead should inspect the uncommitted diff and generated manifest schema before any controlled experiment.
- Status at session end: NOT_SYNCED. The delegated assignment deferred commit and push to the lead and prohibited merging. PR #5 remained open at its previously published head; these changes were local only at that time.
