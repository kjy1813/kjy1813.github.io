# Session 20261217-223600-KST-SISYPHUS-SW-03-CONTENTION - deterministic contention experiment surface

- Start / end (KST, UTC+09:00): 2026-12-17 22:36-22:51
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX Orin host / no new environment snapshot
- Task IDs / track: SW-03 / R-02 / R-06 / SW
- Status: REVIEW
- Base commit / branch: `220db5892e55e609f2076a2958aa84d8c6033cf3` / `sdv/SW-03-runtime`
- Source changes: runtime trace/timing API, deterministic scheduler tests, runtime baseline task graph/CLI/schema, CMake/README/tracking; uncommitted and NOT_SYNCED
- Objective: provide a runnable multi-task and burst contention comparison surface with independently configured periods, deadlines, priorities, worker/queue choices, truthful stage timing, and separate worker thread CPU versus wall intervals without running an AGX performance experiment

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 22:36 | Recorded BACKLOG claim at source `220db58` before source edits | 0 | Scope reserved for scheduler/runtime tests, timing, CLI and durable schema; old AGX evidence excluded from edits. |
| 22:39 | Added scheduler acceptance tests, then built `runtime_scheduler_tests` | expected compile failure | Missing `Dequeued`, event sequence and thread CPU fields demonstrated the tests were red before implementation. |
| 22:43 | Added the CLI contention CTest, then ran it | expected failure | Existing CLI rejected repeatable `--task` and `--trace-capacity`, confirming the new surface was absent. |
| 22:48 | Fresh workspace-local CMake/Ninja strict build and focused CTest | 0; 4/4 pass | Scheduler, bundle success, contention and actual interruption paths passed. No package or persistent setting changed. |
| 22:48 | Full CTest | 0; 15/15 pass in 0.45 s | Runtime lifecycle/start failure/signal/CLI/provenance/interruption/common-platform regressions passed. |
| 22:49 | Direct short `runtime_baseline` functional run with two tasks, two workers, queue 2, EDF, tracing on, seed 23 | 0 / PASS | Six simultaneous releases produced 4 late completions and 2 `DROPPED_QUEUE_FULL`; trace events 18, trace loss 0. This demonstrates functional contention only, not performance. |
| 22:50 | JSON parse, independent SHA-256 and old-run diff/hash audit | pass | Final staging config hash `be35dc78...bf29c`; result hash `4fa055de...dbc3`; both match manifest. Original 2026-12-14 run directory has no diff and its seven current file hashes were reread. |

## Technical decisions and alternatives
- Trace events now carry lock-serialized event sequence, enqueue order, worker index, queue/active-worker snapshots, monotonic wall timestamp and optional `CLOCK_THREAD_CPUTIME_ID` sample. Enqueue/dequeue/start/terminal sampling occurs under the runtime mutex, and schema version 2 states that observer and lock overhead is included.
- Repeatable `--task ID,JOBS,PERIOD_NS,DEADLINE_NS,PHASE_NS,PRIORITY,BURST_SIZE,WORK_ITERATIONS` entries define the exact task graph. Equal-release generation uses declaration order then task sequence; runtime policy ties retain enqueue order. Counts must sum to positional `JOBS`.
- Handler return remains both work completion and result delivery. CSV and manifest explicitly state that no independent delivery event exists; no synthetic result-delivery delay was introduced.
- Tracing off yields `TRACE_DISABLED`; pre-work terminal rows use `NOT_APPLICABLE_PRE_WORK`; bounded loss yields `TRACE_LOSS`; otherwise an absent required stage is `MISSING_UNEXPECTED`. Trace loss never changes terminal accounting.

## Problems and failed attempts
- Bare `cmake` was unavailable, and the first workspace-local invocation could not find Ninja. The verified command used only the existing workspace-local CMake/Ninja with command-scoped `PATH` and `LD_LIBRARY_PATH`; no install or system change occurred.
- The first direct smoke exposed an uninitialized checksum on unexecuted queue-full rows. `CompletionRecord` scalar defaults and a regression assertion now require checksum zero; strict build and all tests passed afterward.
- `clangd` is not installed and installation was prohibited, so changed-file LSP diagnostics were attempted but unavailable. GCC 13.3.0 `-Wall -Wextra -Werror -pedantic` is the available static gate.

## Verification
- Fresh strict build: 40/40 build steps completed.
- Focused CTest: 4/4 passed. Full CTest: 15/15 passed.
- Deterministic synchronization tests cover FIFO/static-priority/EDF ordering, equal-key FIFO ties, actual bounded-queue contention, multiworker exact identity/conservation, enqueue-dequeue-start-terminal stage and timestamp ordering, worker thread CPU versus blocked wall interval, and exact trace loss without job-accounting loss.
- Functional fixture: `control` = 3 jobs, period 1,000,000 ns, deadline 400,000 ns, phase 0, priority 9, burst 3, work 100,000; `logging` = 3 jobs, period 2,000,000 ns, deadline 1,500,000 ns, phase 0, priority 1, burst 3, work 100,000; workers 2; queue 2; EDF; seed 23; trace capacity 24. Observed 6 released = 4 late + 2 dropped, with queue-full checksums zero.
- Staging bundle: `/tmp/sdv-runtime-functional-final-2236`; generated schema/version/config/hash behavior is evidence for manual QA only and is not a canonical benchmark artifact.
- The prior `RUN-20261214-AGX-SW-SCHED-TRACE-RPT5` was neither reproduced nor modified.

## Results and limitations
- Schema version 2 raw rows include exact job identity, priority/work input, release/actual release, enqueue/dequeue/worker-start/work-completion/result-delivery/terminal wall timestamps, worker index, handler and worker wall intervals, worker thread CPU interval, stage status, terminal status and checksum.
- Pre-run config/manifest preserve task graph, release model, seed rule, workers, queue, policy, inherited affinity, clocks, trace capacity and instrumentation semantics before work; normal failure and actual SIGKILL lifecycle conventions remain covered.
- This was short host correctness QA with synthetic CPU loops. It does not establish scheduler ranking, calibrated cost, tracing overhead, clock uncertainty, WCET, hard real time, physical CAN/HIL, or an independent result-delivery latency.

## Handoff and sync
- Lead should inspect the uncommitted diff and run controlled AGX comparisons sequentially only after acceptance.
- Status: NOT_SYNCED. No commit, push, merge, package installation, system-setting change, physical CAN operation or AGX performance experiment occurred.
