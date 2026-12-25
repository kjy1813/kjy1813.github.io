# Session 20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE - bounded release-aware CPU scheduling

- Start / end (KST, UTC+09:00): start time not captured; completed 2026-12-19 12:37 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host workspace / no new environment snapshot
- Task IDs / track: SW-03 / R-06
- Status: REVIEW
- Base commit / branch: `0bad496` / `sdv/SW-03-runtime`
- Source changes (files, commit, PR): `sdv-integration` runtime, CLI, tests and documentation plus scoped tracking records; no commit or PR update; NOT_SYNCED
- Objective / requirement / hypothesis: add CPU-only nonpreemptive release-aware dispatch independently of GPU, while preserving FIFO/static-priority/EDF, per-job/exact-release batch admission and exactly-once terminal accounting. This is a correctness implementation, not a performance or real-time claim.

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| not captured | Read AGENTS, project status/backlog/handoff, runtime research/performance constraints, scheduler/runtime/CLI source and tests | 0 | Real surface is `runtime_baseline` into `VehicleServiceFramework`; accounting remains centralized in existing admission/worker terminal paths. |
| not captured | Added deterministic decision tests before implementation and built `runtime_release_policy_tests` | 1, expected RED | Compilation failed on absent policy/types/API, confirming the new contract was not already implemented. |
| not captured | Implemented `release-edf` bounded idle and `cost-slack` candidate selection, immutable forecasts, cost/guard/jitter/horizon/max-defer inputs, forecast identity matching and one-worker gate | 0 | Existing handler remains nonpreemptive; all accepted jobs still use the original terminal accounting path. |
| not captured | Added CLI/config/manifest surface and release-aware CTest | 0 | Both modes are selectable in the real runtime CLI. Missing estimates, missing bounds and multiple workers are rejected. |
| not captured | Refactored oversized touched modules into admission, option parsing, release-plan and collection units | 0 | Strict build and focused tests stayed green after each split. |
| 12:37 | Full strict build and CTest | 0 | 22/22 tests passed in 28.72 seconds. |

## Technical decisions and alternatives
- `release-edf` starts from ready-job EDF. It waits only when the guarded estimated completion would cross a finite-horizon forecast's estimated latest-start point, and only until forecast release plus configured jitter or the ready job's maximum-defer boundary, whichever is earlier.
- `cost-slack` uses the same threat test, but can select a ready job whose guarded estimate fits before the forecast latest-start point. Otherwise it uses the same bounded idle and EDF fallback. The positive reference case distinguishes batch EDF `B,C,A` (C modeled late) from candidate `A,C,B` (all modeled on time); the release-0.8 negative control keeps `B,C,A` modeled on time.
- Release-aware modes require one worker and exact-release batch admission. Multiple workers were rejected rather than assigning unsupported global forecast semantics. FIFO, static-priority, EDF and both existing admission modes remain unchanged/selectable.
- Per-task costs are configured estimates, not inferred from `work_iterations`, measured WCET or a guarantee. Config and manifest record lookahead, jitter, guard, maximum defer, estimates and `individual_feasibility_guarantee=false`.

## Problems and failed attempts
- The first deliberate RED failed to compile because release-aware types and enum variants did not exist; production implementation then made it pass.
- A 0.1 ms manual fixture dispatched C before cost/slack could exploit the modeled gap because host release lateness consumed most of that interval. The requested 0.1 second fixture then exercised the live path and produced worker-start order A, C, B. This is functional timing evidence only, not a benchmark.
- Refactoring option parsing initially triggered `-Werror=misleading-indentation`; splitting the statements fixed the warning. A moved release-plan function initially lacked the qualified `JobRelease` name; qualifying the existing type fixed compilation.
- `clangd` is unavailable and was not installed. Strict GCC 13.3.0 `-Wall -Wextra -Werror -pedantic` compilation is the available static gate.

## Verification
- Focused CTest regex covering scheduler, batch, release policy, lifecycle and CLI release policy passed 5/5.
- Full build exited 0. Full CTest passed 22/22 in 28.72 seconds.
- Manual `cost-slack` live CLI run with A/B release 0 and C release 0.1 seconds emitted worker-start event order A, C, B, three `COMPLETED_ON_TIME` terminals, zero losses and zero deadline misses.
- Manual `release-edf` live CLI run on the same graph emitted C, B, A and three exactly-once completed terminals.
- `--help` exposes both modes, required bounds/estimates and the no-guarantee statement. A multi-worker release-aware invocation returned usage failure as designed.
- Changed source modules are at or below 241 pure lines after responsibility splits. `git diff --check` and final status review remain part of handoff verification.
- NOT_RUN: no benchmark, AGX workload, GPU work, install, system/security/power/clock setting change, physical CAN/HIL action, commit, push or PR update.

## Results and limitations
- The runtime now has two real CPU-only release-aware modes with finite forecasts, explicit estimate uncertainty controls, bounded idling and starvation fallback. A running handler is never preempted.
- The policy does not guarantee individual feasibility. Estimates can be wrong, dispatch can be late, interference can be unmodeled and arrivals beyond the horizon are ignored. No performance ranking or hard-real-time result is established.
- Exact terminal accounting remains in the existing runtime paths; trace loss remains independent from terminal outcomes. Baseline compatibility is covered by the full suite.

## Handoff and sync
- Lead should inspect policy math, request/forecast identity validation, single-worker restriction and config provenance before any sequential AGX experiment.
- Work is local and NOT_SYNCED at base `0bad496`; no commit/push was requested or performed. Private untracked experiment files were not read, edited or removed.

## Correctness hardening continuation - 2026-12-19 13:02 KST
- Oracle review identified seven blockers: forecast lifecycle reuse, modeled-only order assertions, single-dispatch admission, nonconservative multi-forecast selection, stop/jitter/TTL waits, quadratic/nested forecast scans, and fail-open collection identity/clock handling.
- Failing-first focused tests reproduced jitter-boundary, API, post-dequeue, terminal-admission, TTL-wake and duplicate-terminal defects. The initial focused run failed 3/3 as expected; after fixes, focused CTest passed 3/3.
- The runtime now persists observed forecast indices after dequeue and terminal admission outcomes, filters them from later decisions, rejects release-aware `dispatch()`, chooses the minimum guarded latest-start threat, bypasses anticipation while stopping, wakes at TTL, expires against current monotonic time, and treats jitter equality as expired.
- Validation and queued-forecast selection are linear through hash sets; forecast identity matching uses a runtime index; an explicit 100,000-forecast cap matches the generated-release ceiling. Collection rejects duplicate exact identities and invalid clock intervals.
- New worker tests exercise real handlers and assert positive A,C,B and negative B,C,A start order. Strict GCC 13.3.0 `-Wall -Wextra -Werror -pedantic` build passed and the final full CTest passed 24/24 in 29.92 seconds when the workspace-local CMake/Ninja directory was supplied to nested provenance tests.
- Manual positive and negative `runtime_baseline` CLI runs each produced three `COMPLETED_ON_TIME` terminals, zero misses/losses and complete trace telemetry. Their 10-iteration handlers complete far faster than configured estimates, so observed CLI order is not used as scheduler-policy evidence.
- `git diff --check` passed. Touched source/test modules are at or below 225 lines. `clangd` remains unavailable by prior user decision. No benchmark, AGX/GPU run, install, system setting, commit, push or PR update occurred; work remains NOT_SYNCED.

## Second independent review continuation - 2026-12-19 13:24 KST
- The next Oracle review found four remaining blockers: wait could pass guarded latest-start, expired queued work could cause false queue-full while a worker was active, each decision rebuilt/scanned all forecasts under the mutex, and clock failure could strand accepted work or invent a handler-failure timestamp.
- Focused RED passed as evidence by failing all 4 targeted test executables: latest-start/both-threat/window traversal, active-worker capacity reclaim, injected clock failure, and CLI estimate-semantics provenance.
- Policy now wakes at the minimum of maximum-defer, jitter and guarded latest-start, and excludes threats at or after latest-start. The two-threat fixture uses a later-deadline forecast with the earlier latest-start, preventing deadline-order substitution.
- Forecasts are sorted by release once. A segment tree stores the minimum guarded latest-start over release ranges; lookup and observation removal are O(log N), observed arrivals are removed at admission, and the 10,001-forecast fixture examines only the single in-window forecast. A zero clock sample is rejected before any index query, so failure is not treated as a monotonic cursor value.
- Admission reclaims every TTL-expired pending entry under the existing mutex before capacity, recording the existing `Expired/TtlExpiredBeforeWork` outcome exactly once. A blocked-worker queue-capacity-one fixture proves the replacement request is accepted and counts conserve three releases as two completions plus one expiry.
- Runtime options provide an injectable monotonic clock for deterministic failure tests. A zero sample marks `clock_failed`, stops admission/work, clears and counts queued/interrupted accepted work as `unfinished_after_drain` and deadline misses, wakes waiters, and lets `stop()` join promptly. No terminal outcome or timestamp is fabricated, and no clock failure is classified as handler failure/drop.
- Final strict build passed and full CTest passed 26/26 in 30.36 seconds. Direct positive and negative CLI runs each emitted three `COMPLETED_ON_TIME` records, zero loss/misses and complete traces. Config now records `estimated_cost_semantics=configured_not_measured_execution`; the observed CLI start orders are not used as modeled cost/slack evidence.
- No benchmark, AGX/GPU workload, install, settings change, commit, push or PR update occurred. Work remains NOT_SYNCED and requires another independent review before benchmark use.

## Forecast identity and feasibility closure - 2026-12-19 14:05 KST
- Final review found two admission-integrity gaps: timing-identical jobs could swap forecast indices because matching omitted `JobId`, and startup did not reject forecasts whose configured cost plus guard exceeded the release-to-deadline interval.
- Failing-first evidence reproduced both defects: `runtime_release_policy_tests` failed guarded infeasibility and `runtime_release_worker_tests` accepted the swapped timing-identical jobs.
- `ReleaseForecast` now carries the exact `JobId`. Configuration requires valid, unique forecast job identities and unique indices; batch admission compares the complete request identity as well as index, timing and cost. The baseline runner copies `planned.release.id` into each forecast.
- Guarded feasibility is checked as `cost <= interval` followed by `guard <= interval - cost`, avoiding additive unsigned overflow. Tests cover a normal infeasible case, an overflow counterexample, equality at the boundary, duplicate job identity and index swapping.
- Two legacy stop/TTL fixtures used impossible 100 ms costs in 50 ms intervals. They were corrected to feasible exact-boundary 100 ms costs in 100 ms intervals while preserving the intended anticipatory wait.
- Strict GCC build passed. The first full CTest invocation passed 25/26; only the nested provenance fixture failed because workspace-local Ninja was absent from `PATH`. With the documented command-scoped tool path, final CTest passed 26/26 in 31.09 seconds after the identity uniqueness check retained average-constant-time hash validation. `clangd` remains unavailable by prior user decision.
- Direct CLI QA: `--help` described the release-aware contract; a valid three-job `cost-slack` run produced three `COMPLETED_ON_TIME` terminals, zero loss/misses and complete telemetry; a guarded-infeasible release-aware run failed to configure/dispatch/drain as designed.
- `git diff --check` passed. No benchmark, AGX/GPU workload, install, settings change, commit, push or PR update occurred. Work remains local and NOT_SYNCED.

## Fixed-guard control and decision timing - 2026-12-19 18:06 KST
- Oracle follow-up required a cost-independent fixed lookahead/guard control and a valid decision-overhead metric before any new controlled experiment. The earlier 112-bundle comparison remains immutable; this source change does not backfill its equal dequeue/start timestamps.
- Three source hypotheses were confirmed: dequeue/start reused one sample taken before `next_dispatch`; both existing release-aware policies used estimated costs; the worker condition-variable wait reacquires the runtime mutex before returning, providing a precise start boundary that excludes wait/lock acquisition.
- Failing-first strict compilation rejected the new fixed policy and decision-bound fields because neither existed. GREEN policy coverage proves fixed guard chooses ordinary EDF outside its pre-release window, boundedly idles inside it, and neither requires nor consults request/forecast cost estimates.
- Decision start is sampled while holding the runtime mutex, immediately after `queue_changed_.wait` returns and immediately before `next_dispatch`. Decision completion is sampled immediately after `next_dispatch`, before selection lookup, queue erase, forecast observation, trace recording or handler work. Duration is completion minus start and includes scheduler plus monotonic sampling overhead; trace-disabled/lost rows retain explicit availability semantics.
- An injected monotonic clock returned dispatch=100, decision start=200, decision completion=230 and completion=300 after a real 20 ms pre-dispatch worker wait. The dequeue trace reported exactly 200/230 and 30 ns, proving the metric excludes that unrelated wait.
- The first full suite exposed one additive-CSV consumer that assumed `telemetry_status` was the last column; its regression was updated to require complete decision bounds. Final strict build and CTest passed 26/26 in 31.37 seconds.
- Direct `fixed-guard` CLI QA with three tasks and no estimates exited 0, emitted three `COMPLETED_ON_TIME` rows, zero misses/losses, complete telemetry, and decision durations 3,233/5,888/6,592 ns. These values only prove populated monotonic bounds and are not a benchmark or performance comparison. `--help` lists the new mode; a two-worker invocation exited 2.
- No benchmark, new AGX experiment, global setting, commit, push or PR update occurred. Work remains local and NOT_SYNCED pending lead review and a separately preregistered downstream experiment.

## Oracle telemetry/TTL closure - 2026-12-19 18:14-18:35 KST
- Oracle found that wait/defer `next_dispatch` decisions were timed then discarded, selected dequeue/start reused the pre-decision start, TTL was checked against that stale sample, and fixed guard accepted lookahead shorter than guard.
- Deterministic RED used admission/start/completion 100/200/230 and TTL 220: the handler ran instead of producing `ExpiredBeforeWork`. A wait-event fixture failed to compile because no dispatch telemetry API existed. Direct runtime start accepted fixed lookahead 10/guard 11.
- The runtime now retains a separately bounded dispatch-event stream. Selected events carry scheduler bounds and exact job/enqueue identity. Wait events add requested absolute wake, actual post-wait resume, duration from decision completion, and `REQUESTED_DEADLINE`, `NOTIFIED_OR_SPURIOUS`, `STOPPING`, or `CLOCK_UNAVAILABLE`; selected wake fields are `NOT_APPLICABLE`. Capacity loss and unavailable clock samples have distinct counters.
- After a selected decision, the queue item is removed before the dequeue clock sample; TTL is checked against that sample; worker start is sampled after TTL immediately before handler. Failure/regression at decision completion, resume, dequeue, start or completion invalidates without inventing later timestamps or terminal reasons. Fixed guard alone requires `lookahead_ns >= guard_ns`, with equality accepted.
- CLI bundles retain one job row per release in `result.csv` and every retained dispatch outcome in separately synced/hashed `decisions.csv`. Config/manifest record exact scheduler, wait and stage boundaries plus dispatch event/loss/clock-unavailable counts.
- Focused tests cover exact 200/210 scheduler, 205 requested/220 actual wake, 240 dequeue/250 start, expiry during selection, capacity zero, resume/post-selection clock failure, stop interruption and fixed-bound reject/equality. Strict build and full CTest passed 26/26 in 31.26 seconds. The first CTest command did not launch because its local-library environment applied only to the preceding build; the corrected command-scoped invocation passed.
- Manual functional QA produced three `COMPLETED_ON_TIME` jobs and four dispatch events: one wait labeled `NOTIFIED_OR_SPURIOUS` because the future release notification resumed before its requested deadline, then C/B/A selections. Trace loss, dispatch loss and unavailable-clock counts were zero; both CSV hashes were available. Invalid lookahead 999/guard 1000 exited 2 and help states the invariant.
- No benchmark, system/global setting, commit, push, PR update or modification of old experiment evidence occurred. Clock uncertainty remains unknown; retained samples are observations, not clock-accuracy, WCET, feasibility or hard-real-time guarantees. Work remains NOT_SYNCED.
