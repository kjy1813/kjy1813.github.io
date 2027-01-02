# Session 20261217-235000-KST-SISYPHUS-SW-03-EVIDENCE-INTEGRITY

- Start / end (KST, UTC+09:00): 2026-12-17 23:50-2026-12-18 00:05 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX host / existing workspace-local CMake toolchain
- Task IDs / track: SW-03 / R-02 evidence integrity review fixes
- Status: REVIEW
- Base commit / branch: `220db5892e55e609f2076a2958aa84d8c6033cf3` / `sdv/SW-03-runtime`
- Source changes (files, commit, PR): runtime clock/telemetry, baseline CSV/manifest, CMake provenance inputs, tests and scoped records under `sdv-integration/`; uncommitted and NOT_SYNCED
- Objective / requirement / hypothesis: use one explicit wall-clock API; retain canonical terminal time independently of optional trace stages; preserve queue/event telemetry with honest high-water completeness; refresh source provenance for contributing CMake changes; do not run a performance benchmark

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 23:53 | `cmake --build /tmp/opencode/r01-runtime-provenance-build --target runtime_scheduler_tests` with workspace-local `PATH`/`LD_LIBRARY_PATH` | 1, expected RED | Strict compile failed because `zonalsdv::sdv::monotonic_now_ns` did not exist. |
| 23:53 | `ctest --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_contention$' --output-on-failure` | 8, expected RED | Artifact regression failed because `trace_terminal_ns` and retained queue/event telemetry columns were absent. |
| 23:53 | `ctest --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_build_provenance$' --output-on-failure` | 8, expected RED | Editing copied `sdv-integration/CMakeLists.txt` did not refresh the generated provenance header. |
| 23:56-00:01 | Repeated focused build/CTest while implementing; retained failed outputs | intermediate failures, then 0 | Fixed strict aggregate initialization, CSV test parsing, absolute CMake dependencies, configure-time configuration capture, and the provenance fixture's clean-state setup. |
| 00:01 | Focused scheduler/contention CTest and provenance CTest | 0 | Scheduler/contention 2/2 passed; provenance 1/1 passed in 26.44 s with source and both CMake inputs, unknown Git, and no-op coverage. |
| 00:02 | `cmake --build /tmp/opencode/r01-runtime-provenance-build` | 0 | GCC 13.3.0 strict `-Wall -Wextra -Werror -pedantic` build completed. |
| 00:03 | First full `ctest --test-dir ... --output-on-failure` | 8 | 15/16 passed; bundle-success expected the old source-capture method text. The assertion was updated to the new configure/build-time wording. |
| 00:04 | Three short direct CLI functional runs: tracing complete, disabled, and capacity-1 loss | 0 for all | Complete run retained queue high-water 2 and event/source fields; disabled and loss runs retained canonical `terminal_ns` while `trace_terminal_ns` was absent. Loss run reported 1 retained event, 3 lost events, high-water 1, and `TRACE_LOSS`. |
| 00:05 | Final full CTest and unchanged rebuild | 0 | CTest 16/16 passed in 27.03 s; the following build reported `ninja: no work to do.` |

## Technical decisions and alternatives
- Runtime decisions, runtime trace, and baseline runner samples now call one exported `clock_gettime(CLOCK_MONOTONIC)` wrapper. Absolute sleeping remains on `CLOCK_MONOTONIC`; worker CPU samples remain explicitly separate on `CLOCK_THREAD_CPUTIME_ID`.
- CSV `terminal_ns` is the mandatory `TerminalOutcome::terminal_ns`. Optional `trace_terminal_ns` remains separate and is used only for trace-stage completeness and trace-derived worker intervals, so disabled/lost tracing cannot erase the terminal ledger.
- Retained stage records append event sequence, enqueue order, queue depth, and active-worker snapshots after the existing CSV columns. `observed_queue_depth_high_water` is derived from retained trace snapshots: null when tracing is disabled and explicitly a lower bound when `telemetry_status=TRACE_LOSS`.
- Source state is captured during CMake configure for contributing configuration changes and by the dependency-driven command for contributing sources. Both project CMakeLists are explicit inputs; unchanged builds remain no-op.

## Problems and failed attempts
- The first provenance assertion used generated-header timestamp formatting, then content comparison, while the fixture was already dirty from its source-edit phase. It could not distinguish a stale `true` state. The fixture now commits the prior edit, regenerates a clean baseline, and verifies each CMake edit independently before committing it for the next case.
- The first complete full suite exposed only stale expected manifest wording; no runtime behavior failed. The focused bundle test passed after updating the assertion.
- `clangd`, CMake, and Markdown language servers are unavailable and were not installed. Diagnostics were invoked for every changed source/document type; strict GCC compilation and CTest are the available static/runtime gates.

## Verification
- RED evidence: scheduler strict compile exit 1; contention CTest exit 8; build-provenance CTest exit 8.
- GREEN evidence: strict full build exit 0; focused tests pass; final CTest 16/16 pass in 27.03 s; unchanged build is a no-op.
- Manual complete bundle: `/tmp/opencode/runtime-evidence-complete-20261218T0003`, result SHA-256 `f771984a7b285fda73c18abb2852000090941e13677701d9c3954e7f9e697a63`; manifest records shared clock API, dirty source, queue high-water 2, zero trace loss, `COMPLETE`.
- Manual disabled bundle: `/tmp/opencode/runtime-evidence-disabled-20261218T0003`, result SHA-256 `003a5b8ad13bfd8b741cbcbd56bc4eed099d9fc505ada8b34fce1276abed0ce0`; canonical terminal present, trace terminal absent, high-water null, `TRACE_DISABLED`.
- Manual loss bundle: `/tmp/opencode/runtime-evidence-loss-20261218T0003`, result SHA-256 `9da79c4b85e2f3d0cfdef8d196c53e3682f731d09fba05323edc2f4cab32c893`; canonical terminal present, trace terminal absent, retained high-water 1, trace loss 3, `TRACE_LOSS`.
- These were short host functional checks with synthetic CPU work, not AGX performance benchmarks or reusable performance evidence.

### Exact command ledger
`TOOLS` denotes the existing workspace-local tool root without publishing its host-private absolute path; every CMake/CTest command used only this command-scoped environment:

```text
PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/cmake" --build /tmp/opencode/r01-runtime-provenance-build --target runtime_scheduler_tests
# exit 1, expected RED: monotonic_now_ns was undeclared

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_contention$' --output-on-failure
# exit 8, expected RED: result rows missing trace_terminal_ns

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_build_provenance$' --output-on-failure
# exit 8, expected RED: editing sdv-integration/CMakeLists.txt did not refresh provenance

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^(runtime_scheduler_tests|runtime_baseline_contention)$' --output-on-failure
# exit 0, 2/2 passed

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build -R '^runtime_baseline_build_provenance$' --output-on-failure
# exit 0, 1/1 passed in 26.44 s

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/cmake" --build /tmp/opencode/r01-runtime-provenance-build
# exit 0, strict build completed

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/ctest" --test-dir /tmp/opencode/r01-runtime-provenance-build --output-on-failure
# first exit 8, 15/16 passed; stale bundle-success method text
# final exit 0, 16/16 passed in 27.03 s

/tmp/opencode/r01-runtime-provenance-build/runtime_baseline qa-evidence-complete 1 4 100000 1 2 fifo on 1000000 1000000 --trace-capacity 32 --bundle-output /tmp/opencode/runtime-evidence-complete-20261218T0003 --task control,4,1000000,1000000,0,1,4,100000
/tmp/opencode/r01-runtime-provenance-build/runtime_baseline qa-evidence-disabled 1 1 10 1 1 fifo off 1000000 1000000 --bundle-output /tmp/opencode/runtime-evidence-disabled-20261218T0003
/tmp/opencode/r01-runtime-provenance-build/runtime_baseline qa-evidence-loss 1 1 10 1 1 fifo on 1000000 1000000 --trace-capacity 1 --bundle-output /tmp/opencode/runtime-evidence-loss-20261218T0003
# each exit 0; observed artifact semantics and hashes are listed above

PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/cmake" --build /tmp/opencode/r01-runtime-provenance-build
# exit 0: ninja: no work to do.

git diff --check
# exit 0, no output
```

### Files changed in this continuation
- Runtime/build surface: `sdv-integration/CMakeLists.txt`, `README.md`, `include/sdv/runtime.hpp`, `src/runtime.cpp`, `src/runtime_telemetry.cpp`.
- Artifact surface: `tools/runtime_baseline.cpp`, `runtime_baseline_internal.hpp`, `runtime_baseline_runner.cpp`, `runtime_baseline_output.cpp`, `runtime_baseline_manifest.cpp`.
- Regressions: `tests/runtime_scheduler_tests.cpp`, `runtime_baseline_contention.cmake`, `runtime_baseline_build_provenance.cmake`, `runtime_baseline_bundle_success.cmake`.
- Scoped records: this session and index, `log.md`, `STATUS.md`, `BACKLOG.md`, and `agent-records/handoff/LATEST.md`.

## Results and limitations
- Exactly-once terminal outcome size/full-identity checks and trace-loss accounting are unchanged. Terminal timestamps now survive optional trace absence, and raw retained trace source fields are no longer discarded.
- Observed high-water is trace evidence, not an independent always-on runtime maximum. It is complete only when telemetry status is `COMPLETE`; under loss it is a lower bound.
- Clock uncertainty, power, thermal state, calibrated application cost, scheduler ranking, and performance impact remain unmeasured or unknown.

## Handoff and sync
- Lead should inspect this evidence-integrity delta with the existing uncommitted schema/provenance work before any controlled AGX experiment.
- Status: NOT_SYNCED. No commit, push, merge, package installation, system/device change, physical CAN action, or performance benchmark occurred.
