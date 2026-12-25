# Session 20261218-021452-KST-SISYPHUS-SW-03-SCHEDULER-CONFLICT - deterministic scheduler conflict assertion

- Start / end (KST, UTC+09:00): 2026-12-18 02:14-02:18
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host workspace / no new environment snapshot
- Task IDs / track: SW-03 / R-02 / R-06 / SW
- Status: REVIEW
- Base commit / branch: `b8bd9e0328377474b35894c1cce4e5c7093ba382` / `sdv/SW-03-runtime`
- Source changes (files, commit, PR): `sdv-integration/tests/runtime_scheduler_tests.cpp` and scoped tracking records; no production runtime change, no commit, and NOT_SYNCED
- Objective / requirement / hypothesis: strengthen the existing one-worker scheduler gate without sleeps or benchmark timing. Queue A (priority 1, deadline origin +8 ms), B (priority 9, +5 ms), and C (priority 3, +2 ms) must all be observable as pending before release; FIFO must choose A first, static priority B first, and EDF C first.

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 02:14 | Read current scheduler fixture, runtime queue API/policy, active claim, prior session records, and handoff | 0 | The existing `scheduled_order` fixture already had the required one-worker blocker and distinct policy sequences. It lacked observable pending-depth proof and used literal expired deadlines. |
| 02:15 | Claimed the narrowed assertion-only scope in `BACKLOG.md` | 0 | Reserved only the scheduler test plus session/tracking records; production runtime and AGX evidence excluded. |
| 02:16 | Configure/build scheduler test, then run a negative-control expectation for static priority | 1, expected RED | The fixture observed three pending jobs and FIFO A/EDF C, then failed the intentionally incorrect static-priority order. This demonstrated B-first policy selection is distinguishable. |
| 02:17 | Restore B-first expectation and build the full runtime project with workspace-local CMake/Ninja | 0 | Strict GCC 13.3.0 build completed with the project warning gate. |
| 02:17 | Direct `runtime_scheduler_tests`, focused CTest, and `runtime_baseline --help` | 0 | Direct test printed pending-depth plus FIFO A/static B/EDF C passes; focused CTest passed 1/1; CLI help printed usage. |
| 02:18 | Full CTest | 0 | All 16/16 tests passed in 26.79 s. |

## Technical decisions and alternatives
- Reused `scheduled_order` rather than creating a duplicate fixture. It now captures one monotonic origin, derives all four requests from it, and checks `queue_depth() == 3` before the gate release.
- Retained full-order expectations in addition to the requested first-choice checks, so the original ordering coverage is not weakened.
- No sleeps were added to the scheduler-conflict fixture. The condition-variable blocker provides deterministic enqueue-before-release synchronization; existing unrelated timing tests remain unchanged.

## Problems and failed attempts
- The deliberate RED negative control expected FIFO order from static priority. It exited 1 after the new pending/FIFO/EDF checks passed and the static-priority check failed. The expected B-first order was restored immediately; this is test-strength evidence, not a runtime defect.
- `clangd` is unavailable and Markdown has no configured language server. Diagnostics were attempted without installing tooling; strict compilation and CTest are the available static/runtime gates.

## Verification
- RED command: `PATH="$TOOLS/usr/bin:$PATH" LD_LIBRARY_PATH="$TOOLS/usr/lib/aarch64-linux-gnu" "$TOOLS/usr/bin/cmake" -S "$PROJECT/sdv-integration" -B "$BUILD" -G Ninja && "$TOOLS/usr/bin/cmake" --build "$BUILD" --target runtime_scheduler_tests && "$BUILD/runtime_scheduler_tests"`; exit 1 only because the temporary static-priority expectation was intentionally wrong.
- GREEN commands: `"$BUILD/runtime_scheduler_tests"`; `"$TOOLS/usr/bin/ctest" --test-dir "$BUILD" -R '^runtime_scheduler_tests$' --output-on-failure`; `"$TOOLS/usr/bin/ctest" --test-dir "$BUILD" --output-on-failure`; and `"$BUILD/runtime_baseline" --help` all exited 0.
- The direct scheduler surface printed all three required assertions. Full CTest passed 16/16. `git diff --check` passed after record updates.
- NOT_RUN: no AGX workload, performance benchmark, sleep-based timing measurement, physical CAN/HIL action, package installation, system-setting change, commit, push, or merge. This host-only correctness fixture does not establish scheduler performance, ranking, clock uncertainty, or real-time behavior.

## Results and limitations
- The test now proves that A/B/C are simultaneously pending under a controlled one-worker blocker before policy selection. It uses `monotonic_now_ns()` and real absolute offsets rather than expired literals.
- Existing runtime implementation was sufficient; no production source changed. The check validates deterministic policy semantics only, not behavior under multiworker contention or an AGX workload.

## Handoff and sync
- Lead may inspect and commit the scoped test/record delta, then run the separately planned controlled AGX workload. Preserve the distinction between this host functional test and any performance evidence.
- Status: NOT_SYNCED. User direction prohibited commit, push, merge, dependencies, and system changes in this session.
