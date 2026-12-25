# Project log

All times KST (UTC+09:00); if exact minute unavailable use date and explicitly mark time unspecified. Append-only record; correct errors with a new entry, not silent edits.

## 2026-12-20 01:37-01:57 KST - SW-03 CPU blocking-boundary partial
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06 / PERF-01, dirty base `0bad496`; no runtime source/GPU/install/settings/commit/push.
- Design: preregistered nine-candidate calibration, six fixed offsets, seven single-worker dispatch methods, 5 ms negative control, trace-off pairs, guard and estimate ablations; 276-process serial order and safety limits frozen before outcomes.
- Calibration: nearest selected A/B/C candidates 176k/416k/264k iterations measured 0.919/1.936/1.106 ms medians, above targets; no post-outcome tuning. Main actual medians were 0.695/1.653/1.043 ms.
- Stop/result: 80 study processes passed; process 81 failed before jobs because 120% C estimate plus guard exceeded C deadline, triggering the predeclared stop. 1,440/1,440 observed identities conserved, with 1,242 on time and 198 late; all 5 ms controls had zero misses. Only repetition 1 exists.
- Blocker: retained binary has the old 15-column decision schema and no no-ready manifest fields while current dirty source defines them. No-ready is unavailable, not zero; no complete matrix or causal/ranking claim. See [run](agent-records/experiments/2026-12-20/RUN-20261220-013722-SW03-BLOCKING-BOUNDARY/summary.md).
- Closeout: 14/14 manifest artifacts, 360/360 raw artifacts, and 36/36 top-level archive entries verify; 4/4 tests pass; all nine new record links resolve; binary hash matches; no runtime process remains.

## 2026-12-19 19:03-19:18 KST - R-06 experiment correction revision 1
- Actor/task: Sisyphus-Junior (OpenCode), R-06 evidence correction; no runtime source/workload/build/settings/commit/push.
- Preservation: all 93 raw bundles and every v1 interpretation/provenance file remain byte-preserved with raw and v1 inventories. Correction is append-only.
- Corrections: five user-space dispatch configurations are not OS schedulers; quantiles are floor-index, not nearest-rank; exact forecast consumption and seeded randomness are unproven; phase-first order is method-imbalanced; source tar is non-buildable and binary unarchived.
- Derived evidence: exact config/result/selected identity audits pass; order and floor-index trace-pair derivations are now archived. Guard 1 ms improved C p99 4.975 ms while worsening A/B p99 0.824/4.149 ms, queue p99 0.813 ms, high-water and makespan. No causal/general benefit claim.
- Verification: failing-first correction test, GREEN test/compile/deterministic compare, no-excuse audit, 93-bundle audit and raw/v1/correction hashes pass. See [revision 1](agent-records/experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/corrections/rev-001/README.md).

## 2026-12-19 18:46-19:00 KST - SW-03 decision-instrumented CPU comparison
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06 / PERF-01, dirty base `0bad496`; local evidence `NOT_SYNCED`.
- Design: one-worker serial CPU-only study of per-job EDF and matched batch EDF/fixed-guard/release-EDF/cost-slack, five balanced main blocks at practical 1/15 ms phases, three guard/jitter/estimate ablation blocks, and five alternating trace pairs. Frozen isolated p95 estimates replaced prior confounded estimates before outcomes.
- Results: 93/93 bundles passed; 2,850/2,850 unique jobs conserved and completed on time; 2,730 decisions retained with zero loss. Main methods had zero misses and matched batch orders in this fixture. Fixed guard 1 ms produced 30 waits, `CBA` order and zero misses; trace pairs were descriptively positive but not causal proof.
- Integrity/limits: full CTest 26/26, analyzer test/compile/deterministic compare, every bundle hash and raw inventory pass. Trace-off queue/decision metrics and general idle remain null; five/three repeats have no inferential CI. No GPU, settings, install, commit or push. See [run](agent-records/experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/summary.md).

## 2026-12-19 18:14-18:35 KST - SW-03 dispatch telemetry and TTL boundary closure
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; prior experiment bytes/results unchanged.
- RED: injected admission/start/completion clocks 100/200/230 with TTL 220 executed the handler, proving TTL used stale pre-decision time. A bounded wait-event test did not compile because no dispatch telemetry API existed. Direct fixed guard accepted lookahead 10/guard 11.
- Fix: every retained selected/wait `next_dispatch` outcome has scheduler bounds. Wait rows additionally retain requested wake, actual resume, wait duration and explicit deadline/notified-or-spurious/stopping/clock-unavailable reason. Dequeue is sampled after removal; TTL is checked there; start is sampled after TTL immediately before handler. Fixed guard requires lookahead at least guard. Separate bounded `decisions.csv` is synced/hashed and dispatch loss/clock-unavailable counts are in summary/manifest.
- Evidence: deterministic tests cover expiry during selection, 200/210 decision plus 205 requested/220 actual wake, post-removal 240 dequeue/250 start, capacity loss, resume/post-selection clock failure without fake times, stopping wake, and fixed-bound reject/equality. Strict build and full CTest passed 26/26 in 31.26 seconds.
- Manual functional CLI: valid three-job fixed guard produced three on-time terminals, one `NOTIFIED_OR_SPURIOUS` wait plus three selected events, zero trace/dispatch loss, zero unavailable clocks, complete telemetry and available hashes for both CSVs. Invalid lookahead 999/guard 1000 exited 2. No benchmark, system change, commit, push or old-evidence modification. NOT_SYNCED.

## 2026-12-19 18:06 KST - SW-03 fixed-guard control and decision timing
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; previous measured bundles/results preserved unchanged.
- RED: focused strict compilation failed on missing `SchedulingPolicy::FixedLookaheadGuard` and missing decision start/completion trace fields. Source inspection confirmed dequeue/start reused one pre-decision timestamp and both prior release-aware policies depended on configured costs.
- Changes: `fixed-guard` is separately selectable and cost-independent, uses plain EDF outside `[forecast release - guard, forecast release + jitter)`, and bounded idle inside it. Worker instrumentation samples `CLOCK_MONOTONIC` after wait/lock reacquisition immediately before `next_dispatch` and immediately after it; CSV adds start/end/duration columns and stderr adds duration distribution keys. Config records exact boundaries, cost basis and no-guarantee semantics.
- Verification: policy tests distinguish fixed guard from plain EDF, release-aware EDF and candidate slack; injected-clock worker coverage observes exact 200/230 ns bounds despite a preceding wait. Direct CLI without cost estimates produced three `COMPLETED_ON_TIME` rows, three complete decision samples, zero misses/losses and complete telemetry; unsupported two-worker CLI failed. Strict build and final CTest passed 26/26 in 31.37 seconds.
- Limits: functional correctness only. No performance benchmark, new AGX comparison, global setting, commit, push or PR update. Prior comparison remains corrected and decision overhead remains unavailable for its immutable bundles. See [runtime session](agent-records/sessions/20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE.md). NOT_SYNCED.

## 2026-12-19 15:00-15:22 KST - SW-03 Oracle analysis correction revision 1
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06 / PERF-01 correction, base `0bad496`; analysis only, no new workload/source/settings/commit/push.
- Preservation: raw files, logs, thresholds, v1 `analysis.json`, `summary.md`, analyzer and tests remain byte-identical; original manifest copied to `manifest.v1.json` before adding the correction pointer.
- RED/GREEN: six focused tests reproduced duplicate identity replacement, semantic config mismatch acceptance, null high-water coercion, false zero decision overhead, unfinished-row completion counting and hard-coded task misses; all pass after the minimal correction.
- Validation: all 112 bundles pass configured/expanded/observed/unique identity equality, exact key-set/terminal checks, embedded/file and semantic config checks, and config/result hashes. Expected/observed/unique totals are 3,360.
- Interpretation: task C is headline; pooled p99 diagnostic. Dequeue/start share a timestamp, so decision overhead is null. Cost/slack estimate 0.8 and 1.2 both had zero misses but orders `ACB` and `CBA`. The 0.5 ms lookahead endpoint uses perfect finite known forecasts. Trace-off high-water remains null; completion rate is labeled over release-to-final-completion drain.
- Provenance: all 12 originally hashed source files still matched and were snapshotted; this subset omits CMake/transitive dependencies and is not a complete rebuildable dirty tree. Correction/original/source checksum audits pass. See [revision 1](agent-records/experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/corrections/rev-001/README.md) and [session](agent-records/sessions/20261219-150000-KST-SISYPHUS-SW03-ANALYSIS-CORRECTION.md). NOT_SYNCED.
- Verification: retained-evidence integration test and full CTest 26/26 pass. A failed relative snapshot copy created only an empty directory and was cleaned before the hash-matched retry; a failed shell-quoting readout was rerun with the same corrected artifact and produced the expected strict/null/order fields.

## 2026-12-19 14:33-14:50 KST - SW-03 bounded serial AGX CPU policy comparison
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06 / PERF-01, branch `sdv/SW-03-runtime`, base `0bad496`; runtime source unchanged and local evidence NOT_SYNCED.
- Design: one worker, five exact-release batch policy names plus separately labeled per-job EDF, five rotated main repetitions at practical 1/15 ms phases, and estimate/guard/jitter/lookahead/trace ablations. No GPU, concurrent launch, install or system setting change.
- Calibration: the initial 10x calibration was overloaded (47/60 late per repetition) and preserved. A disclosed pre-comparison 0.4 correction produced 180/180 on time and estimates A/B/C 9.5/21.0/11.7 ms. The 15 ms late phase replaces unusable 8 ms as an explicit practical negative control.
- Results: 112/112 comparison processes exited 0 and all 3,360 analyzed jobs conserved with no drops, expiry, unfinished, starvation proxy or trace loss. Early misses were FIFO/static/batch EDF/per-job EDF 50/35/30/14 of 150, versus 0 for both release-aware modes; every late condition had zero misses. Early orders were `ABC`, `BCA`, `BCA`, mixed, `CBA`, and `ACB` respectively.
- Negative/limiting evidence: estimate/guard/jitter ablations changed no misses; 0.5 ms lookahead caused 18/90 misses for both release-aware modes. Release-aware EDF early exceeded estimate+guard for 62/150 jobs and had 49.999 ms response p99, so policy-dependent cost confounds general ranking. Paired trace deltas had mixed signs and did not resolve positive overhead.
- Verification/limits: strict CTest 26/26, dependency-free analysis tests, Python compile/no-excuse audit and checksum audit pass. MODE_50W unchanged; pre/post tegrastats command failed and only a post retry exists. No fixed-lookahead/guard policy, normalized 0.8 result, application/WCET, hard-real-time or guarantee claim. See [summary](agent-records/experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/summary.md) and [session](agent-records/sessions/20261219-143330-KST-SISYPHUS-SW03-RELEASE-AWARE-CPU-COMPARE.md).

## 2026-12-19 14:05 KST - SW-03 forecast identity and feasibility closure
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; prior local work and unrelated private experiment artifacts preserved.
- Root fixes: each release forecast now carries a valid unique exact `JobId`; batch admission rejects index swaps even when release, deadline and cost are identical. Startup rejects guarded-infeasible forecasts using subtraction rather than overflow-prone addition, while accepting equality at the interval boundary. The baseline runner propagates each planned release identity.
- Evidence: focused RED reproduced both holes. GREEN covers index swap, duplicate forecast index/job identity, ordinary guarded infeasibility, an unsigned-addition overflow counterexample and valid equality. Strict build and final CTest passed 26/26 in 31.09 seconds. The first CTest attempt passed 25/26, with only nested provenance failing until the existing workspace-local Ninja path was supplied.
- Manual QA: a valid three-job `cost-slack` CLI run produced three on-time terminals, zero loss/misses and complete telemetry; a guarded-infeasible release-aware run failed closed; `--help` remained available. `git diff --check` passed.
- Limits: host-only correctness, no benchmark, measured feasibility, AGX/GPU workload, install, settings change, commit, push or PR update. See [session continuation](agent-records/sessions/20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE.md). NOT_SYNCED.

## 2026-12-19 13:24 KST - SW-03 second release-aware correctness review
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; prior local changes and private experiment artifacts preserved.
- Root fixes: anticipatory wake is bounded by guarded latest-start and threats expire at that boundary; admission terminally reclaims queued TTL expirations before capacity; runtime forecast selection uses a release-sorted segment index with O(log N) range-min lookup/removal instead of rebuilding/scanning the full vector; clock failure sets an explicit invalid-run flag, conserves accepted work as unfinished/deadline-missed counts, emits no fake terminal timestamp or invented reason, wakes waiters and stops boundedly.
- Evidence: focused RED failed 4/4 on latest-start, 10,001-forecast traversal, active-worker capacity reclaim, clock invalidation and CLI estimate provenance. GREEN focused tests passed 4/4; final strict build and full CTest passed 26/26 in 30.36 seconds. Worker/order tests remain green. Direct positive/negative CLI runs each emitted three `COMPLETED_ON_TIME` rows with complete traces; config now states `estimated_cost_semantics=configured_not_measured_execution`, so observed CLI order is not represented as modeled-policy proof.
- Limits: host-only correctness, no benchmark, AGX/GPU workload, install, system setting, commit, push or PR update. Further independent review remains required before any benchmark. See [session continuation](agent-records/sessions/20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE.md). NOT_SYNCED.

## 2026-12-19 13:02 KST - SW-03 release-aware correctness hardening
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; prior local release-aware work and unrelated private experiment files preserved.
- Root fixes: forecasts remain observed after dequeue and terminal admission failure; single-item release-aware dispatch fails at the API boundary; threat selection uses minimum guarded latest-start; stop and TTL boundaries override anticipatory waits; jitter equality cannot zero-spin; forecast validation and selection are linear with an explicit 100,000-forecast cap; collection rejects duplicate terminal identities and invalid clock intervals.
- Evidence: blocker-focused RED reproduced jitter, dispatch, lifecycle, TTL-wake and duplicate-terminal failures. Strict GCC build passed; focused CTest 3/3 and full CTest 24/24 passed. Worker fixtures assert actual A,C,B positive and B,C,A negative start order. Live positive/negative CLI runs each conserved three on-time terminals with complete traces; their tiny synthetic handlers do not reproduce configured cost estimates, so CLI order is not used as policy evidence.
- Limits: host-only correctness, no benchmark/AGX/GPU run, install, system setting, hard-real-time or feasibility claim. `clangd` remains unavailable by prior user decision. See the continuation in [session](agent-records/sessions/20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE.md). NOT_SYNCED; no commit/push/PR update.

## 2026-12-19 12:37 KST - SW-03 bounded release-aware CPU scheduling
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06, branch `sdv/SW-03-runtime`, base `0bad496`; private untracked experiment files preserved.
- Changes: added separately selectable `release-edf` bounded idle and `cost-slack` candidate dispatch to the real nonpreemptive worker runtime and `runtime_baseline` CLI. Finite lookahead, release jitter, guard, maximum defer and per-task estimated cost are explicit and hashed. Forecast identity is checked at dispatch; release-aware modes reject multiple workers and require exact-release batch admission.
- Compatibility/accounting: FIFO, static priority, EDF, per-job and same-release batch paths remain unchanged. All accepted jobs still terminate through the existing exactly-once accounting paths; running work is never preempted.
- Verification: expected compile RED reproduced; strict build passed; focused CTest 5/5 and full CTest 22/22 passed. Live host CLI observed `cost-slack` A,C,B and `release-edf` C,B,A with three terminal outcomes and zero loss. Help and unsupported multi-worker error surfaces were exercised.
- Limits: host-only functional correctness, configured estimates rather than WCET, no individual feasibility or hard-real-time guarantee, no benchmark/AGX/GPU run and no performance ranking. See [session](agent-records/sessions/20261219-123732-KST-SISYPHUS-SW-03-RELEASE-AWARE.md). NOT_SYNCED; no commit/push/PR update.

## 2026-12-19 02:50-03:08 KST - R-07 bounded Nsight scheduler controls
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / R-02 / SW-03, branch `sdv/SW-03-runtime`, base `5402a9d`; pre-existing dirty worktree retained.
- Design: one direct CUDA process contained a synchronized GPU-then-CPU negative phase and an asynchronous GPU-plus-CPU positive phase, each marked with NVTX. Exactly one unprofiled and one profiled execution ran serially; no post-result repetition, parallel benchmark, install, or system/security/power/clock change.
- Result: both application runs exited 0 with sample `32.0001`. The Nsight SQLite export has two kernels, four NVTX events, 15 CUDA runtime rows and 1,954 OSRT rows. The negative kernel ended 46,690 ns before its CPU NVTX range; the positive kernel intersects its intended host NVTX range for 13,427,510 ns.
- Blocking diagnostic: `SCHED_EVENTS` is absent. The profiler states it was unable to configure CPU samples/context switches/events and that scheduling information is absent, despite `nsys status -e` reporting process-tree CPU profiling `OK`. NVTX and application core observations are not CPU scheduled intervals, so actual CPU/GPU execution overlap remains UNPROVEN.
- Overhead limitation: unprofiled application elapsed 330,228,839 ns and profiled elapsed 305,939,133 ns. This one fixed-order pair is descriptive only and cannot estimate profiler overhead.
- Evidence: [run](agent-records/experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/summary.md), [session](agent-records/sessions/20261219-025034-KST-SISYPHUS-R07-NSIGHT-OVERLAP-CONTROLS.md), [TS-SW-002](troubleshooting/TS-SW-002-nsight-process-tree-scheduling-absent.md). Raw profiler files remain local-only with checksums in the manifest. NOT_SYNCED; no commit/push/PR.
- Decision/next: R-07 remains blocked. Owner/lead must authorize a separately preregistered privileged/system-wide diagnostic, obtain vendor guidance, or accept scheduler overlap as unavailable. Do not repeat the known-failing configuration or use NVTX as scheduling proof.

## 2026-12-18 12:47-12:57 KST — R-07 overlap proof correction
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / SW-03 correction, branch `sdv/SW-03-runtime`, base `2ed72b2`; no GPU rerun.
- Root defect: original analysis ended the wall interval at work completion but used a thread-CPU delta sampled later at terminal trace. Trace code samples monotonic wall before thread CPU at both endpoints. In retained data, 2,151/2,880 CPU deltas exceed the claimed work wall and 1,167/2,880 exceed even the trace wall; no aligned execution-time lower bound is recoverable.
- Correction: original summary, analyzer, overlap JSON, raw CSVs and profiler files remain unchanged. Append-only revision 1 explicitly supersedes memory 8/8 and compute 2/8 overlap counts, records the preregistered scheduler-overlap gate as not passed, and classifies actual CPU/GPU execution overlap UNPROVEN.
- Post-hoc evidence: under explicit ordered-pairing and constant per-process clock-offset assumptions, 2,560 per-launch host/API brackets and device start/end envelopes are published. They are independently auditable but do not identify CPU scheduled intervals or upgrade the original gate. p99 is exposed as sorted index 88/90 with no interpolation or exclusions.
- Unchanged negative result: both arms remain positive in 5/8 blocks; compute median relative p99 +1.23%, memory +0.16%, below the frozen 7/8 and 5% thresholds. Adaptive remains blocked independently; no adaptive run occurred.
- Verification: failing-first test reproduced the missing correction contract; focused tests, deterministic analyzer rerun, in-memory Python compilation and no-excuse policy pass. Original campaign manifest audit remains 340/340 with zero mismatches. See [correction](agent-records/experiments/2026-12-18/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE/LATEST-CORRECTION.md) and [session](agent-records/sessions/20261218-124746-KST-SISYPHUS-R07-OVERLAP-CORRECTION.md). NOT_SYNCED; no install, system setting, commit or push.

## 2026-12-18 12:20-12:34 KST — R-07 valid profiled GPU contention baseline
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / SW-03, branch `sdv/SW-03-runtime`, base `2ed72b2`, pre-existing dirty contention source recorded.
- Design: separately preregistered eight balanced four-condition blocks with the same CPU graph and GPU workload semantics, common fixed 20 ms/50 Hz cadence, zero overruns, actual kernel/CPU execution overlap proof, and a frozen 7/8-positive plus 5% median paired-p99 contention gate. Adaptive execution was excluded pending that gate.
- Execution: existing extracted Nsight Systems 2026.3.1 traced CUDA while the 32 runs executed serially; no package install, system/power/clock/kernel/container setting or competing AISA workload. CTest passed 20/20 before execution.
- Result: 32/32 runs valid, 2,880 CPU rows, 3,840 GPU rows, all GPU periods exactly 20 ms and zero overruns. The report contains 2,560 kernels. Conservative launch-clock alignment plus CPU thread-time bounds prove actual memory-kernel/CPU execution overlap 8/8 and compute overlap 2/8; host in-flight state was not used as proof.
- Negative contention finding: compute minus host-control median p99 +37.351 us (+1.23%), positive 5/8; memory +5.151 us (+0.16%), positive 5/8. Both fail the frozen gate. One CPU-only miss is retained; no adaptive run occurred.
- Integrity/evidence: original campaign manifest 340/340 hashes match; profiler raw and exported hashes are in the append-only evidence manifest; Python compile, focused test and no-excuse audit pass. See [summary](agent-records/experiments/2026-12-18/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE/summary.md), [overlap analysis](agent-records/experiments/2026-12-18/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE/overlap-analysis.json), and [session](agent-records/sessions/20261218-122021-KST-SISYPHUS-R07-GPU-CONTENTION-BASELINE.md). NOT_SYNCED; no commit or push requested.

## 2026-12-18 11:51-12:10 KST — R-07 controlled repeated campaign
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / SW-03, branch `sdv/SW-03-runtime`, base/source commit `2ed72b2`, dirty source recorded before execution.
- Design: preregistered eight balanced four-condition blocks, 32 serial runs, one-second cooldown, common 250 Hz GPU target, 160 operations, two in-flight streams, aligned host-receipt telemetry, zero-overrun cadence gate, no early stop, no replacements and no post-result tuning.
- Result: all runs and process evidence were retained. CPU-only, host-control and GPU-compute passed 8/8 frozen gates. All eight GPU-memory runs failed only the zero-overrun gate with counts 11, 5, 13, 3, 13, 12, 10 and 8 (75 total), while their aggregate achieved rates remained inside ±1%. Campaign status is `INVALID_CONTROL_GATES`.
- Descriptive partial evidence: median run response p99 was 3.081 ms CPU-only, 3.192 ms host-control and 3.259 ms GPU-compute. GPU-compute minus host-control paired median was +40.761 us with range -1292.260 to +1882.258 us and mixed signs. One of 720 compute-arm CPU jobs missed in `b08-p03-gpu-compute`. No stable or causal effect is claimed.
- Integrity/limits: original manifest audit passes 341/341; final CTest passes 20/20 after restoring the existing command-scoped workspace-local library/tool paths. Device execution overlap is `UNVERIFIABLE_INSTALLED_PROFILER_INCOMPATIBLE`; CUDA events remain device durations only. GPU-memory is excluded from matched inference. No rerun, tuning, adaptation, system install, commit or push. See [summary](agent-records/experiments/2026-12-18/RUN-20261218-115127-R07-CONTROLLED-REPEATED/summary.md), [postanalysis](agent-records/experiments/2026-12-18/RUN-20261218-115127-R07-CONTROLLED-REPEATED/postanalysis.json), and [session](agent-records/sessions/20261218-115127-KST-SISYPHUS-R07-CONTROLLED-REPEATED.md).
- Decision/next: stop this campaign as a preserved negative result. A future design requires separate preregistration, installed compatible overlap tooling, and a condition-feasible cadence before causal or adaptive claims.

## 2026-12-18 (KST, time unspecified) — R-07 validity correction
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / SW-03 correction, branch `sdv/SW-03-runtime`.
- Root cause: the pilot gate used host submit-to-slot-sync lifetime as device overlap, used nonempty/vacuous conservation predicates, omitted achieved GPU cadence/lateness, and pooled telemetry without monotonic workload-window alignment.
- Changes: added exact CPU/GPU identity/status/config validation, non-vacuous paired gates, achieved release rate/lateness/overrun accounting, explicit host slot-lifetime intersection semantics, device overlap `UNPROVEN`, and telemetry comparison unavailable. Added an append-only correction revision with original manifest/raw hashes; original raw and derived JSON remain preserved.
- Observed without rerun: strict record integrity passes. Host-control achieved 400.018 Hz, GPU-compute 400.014 Hz, and GPU-memory 298.740 Hz; GPU-memory accumulated 12,253,454,610 ns release lateness and had 158 period overruns. The one miss remains descriptive only.
- Verification/evidence: failing-first strict fixture reproduced the missing validation contract; focused CTest and full CTest 19/19 pass; Python no-excuse audit passes; 48 manifest entries and 23 immutable raw/config/log hashes match; direct analyzer CLI reports validation true, device overlap UNPROVEN, 298.740 Hz and 158 overruns, while analyzer/pilot usage paths exit 64. See [correction revision 1](agent-records/experiments/2026-12-18/RUN-20261218-105442-R07-AGX-CPU-GPU-CONTENTION-PILOT/corrections/rev-001/README.md). No performance workload, install, settings change, commit or push occurred.

## 2026-12-18 10:45-10:58 KST — R-07 actual CPU/GPU contention pilot
- Actor/task: Sisyphus-Junior (OpenCode), R-07 / SW-03, base `2ed72b2`, branch `sdv/SW-03-runtime`.
- Changes: added a bounded CUDA host/compute/memory load, serial pilot runner, typed analysis and failing-first analysis coverage. Existing EDF runtime semantics remain unchanged.
- Commands/environment: CUDA 13.2 NVCC `sm_87`; workspace-local CMake/Ninja Release build; CTest 19/19. One direct serial pilot used CPU-only, no-kernel host control, GPU compute and GPU memory with identical 90-job EDF same-release CPU work and continuous 50 ms `tegrastats`.
- Original interpretation, superseded by the correction entry above: 360 CPU and 480 GPU rows were present, and host submit-to-slot-sync intersections were mislabeled as overlap. GPU-memory had one C miss; other conditions had zero.
- Failures/limits: extra pedantic NVCC host flags rejected generated line directives, so the recorded repository-standard CUDA profile was used. A suffix-free GR3D parser gap was test-first fixed and analysis/hashes regenerated without rerunning workload. EMC and GPU/EMC frequency were absent. Context7 docs quota was unavailable; installed CUDA headers governed. No install, global setting, repeat smoke, TensorRT inference, adaptation, commit or push.
- Evidence: [run](agent-records/experiments/2026-12-18/RUN-20261218-105442-R07-AGX-CPU-GPU-CONTENTION-PILOT/summary.md), [session](agent-records/sessions/20261218-104542-KST-SISYPHUS-R07-CPU-GPU-CONTENTION.md). Next: lead integrity review, then decide whether replicated/randomized characterization is warranted before adaptive development.

## 2026-12-11 (KST, time unspecified) — Kickoff / M0
- Actor: ChatGPT; user selected shared-platform, two-project approach and requested GitHub collaboration documentation.
- Work: established ZonalSDV scope, P1 E/E architecture/function mapping and P2 SDV integration/runtime, common testbed, provisional requirements, validation/safety plans, roadmap and backlog.
- Decision: one common hardware environment, separate technical hypotheses and evidence. Initial documentation only.
- Evidence: README, ADR-0001, roadmap, track specs and requirements.
- Tests: none. No code build, hardware connection, benchmark or safety certification performed.
- Blockers: hardware and toolchain inventory, precise vehicle model and interfaces, clock synchronization, degree/role verification for future postings.
- Next: CP-01 inventory; CP-02 workload/interface design; EE-01 and SW-01 in parallel after shared schema.

## Entry template
Date/time KST:
Actor / Task:
Base commit / branch:
Objective:
Changes:
Commands and environment:
Observed results (include failures):
Evidence:
Decision / next steps:

## 2026-12-11 (KST, time unspecified) — Performance-first and troubleshooting policy
- Actor: ChatGPT; user requested meaningful resume-grade performance improvements and troubleshooting records.
- Decision: each track targets independently verified performance improvement, with credible baseline, root-cause analysis, fair comparison, repeatability and regression evidence. Candidate target ranges remain provisional until baseline measurement.
- Changes: performance plan, achievement register, troubleshooting index/template, collaboration rules, roadmap, backlog, track objectives and validation protocol.
- Tests: documentation changes only; no hardware/software benchmark executed; no observed incident or verified performance improvement yet.
- Next: CP-01/CP-02, then baseline profiling and selection of primary KPIs. Track failures continuously.

## 2026-12-11 (KST, time unspecified) — ADR-0002 AGX-first primary platform
- Actor: ChatGPT; user explicitly selected AGX Orin as the initial development and evaluation platform, with Orin Nano or other hosts only if expansion is useful.
- Decision: AGX-only development, virtual ECUs and all core P1/P2 optimization measurements are on the critical path. Optional physical MCU/CAN, Orin Nano zone and PC/CI are gated expansions, not prerequisites.
- Changes: ADR-0002, common-platform architecture, README, roadmap, backlog, project-specific measurement guidance, collaboration and status docs.
- Evidence: documentation commit. No code execution, hardware inventory or measured performance yet.
- Next: AGX-01 environment and hardware capabilities; AGX-02 virtual ECU baseline; compare proposed vs baseline on the same AGX.

## 2026-12-11 (KST, time unspecified) — Research-first detailed design v0.2
- Actor: ChatGPT; owner requested personal differentiation, technical depth, meaningful problem solving, performance and an evidence-based personal conclusion.
- Decision/proposal: common thesis on conditional centralization; P1 scenario-aware robust placement; P2 interference/slack-aware AI admission. Owner's stated project goals are confirmed; technical hypotheses and conclusion are not yet confirmed.
- Work: initial public literature/doc screening, detailed system design, algorithm definitions, comparison/falsification protocol, weekly implementation packages, owner decision and conclusion templates.
- Evidence: planning documents only. No hardware commands, code builds, performance data, resolved incidents or literature reproduction executed. Prior art does not establish novelty.
- Next: AGX-01 inventory, R-01/R-02 shared workload & instrumentation; freeze baselines before choosing improvements.

## 2026-12-11 22:36 KST (request time) — Agent execution evidence archive
- Actor: ChatGPT; owner requested all project work performed on AGX Orin, results, process, problems and troubleshooting be captured on GitHub.
- Change: created agent-records/ with structured environment/session/experiment/result/review/handoff templates and indices; updated collaboration rules and links to canonical troubleshooting and achievement registers.
- Evidence: documentation commit only; no AGX access, hardware commands, code builds, test results or observed incidents.
- Next: executing agent records AGX-01 environment snapshot and first session, then commits/pushes scoped evidence and reports PR/commit and sync status.

## 2026-12-11 22:51 KST — First AGX-01 / CP-01 inventory session
- Actor: Hephaestus (OpenCode); task start 22:48 KST; branch `sdv/AGX-01-inventory`; source/base commit `cde6582`.
- Commands/environment: cloned the provided repository in the local workspace; verified clean latest `main`; performed read-only OS/kernel/device/L4T, compiler/runtime, storage, power/thermal, interface and clock checks on the NVIDIA Jetson AGX Orin Developer Kit. Exact sanitized observations and exit outcomes are in the session report and environment snapshot.
- Observed: Ubuntu 24.04.4; kernel 6.8.12-tegra; L4T R39.2.1; MODE_50W; GCC/G++ 13.3.0; Python 3.12.3; Docker 29.7.2; TensorRT library package 10.16.2.10. CMake/NVCC unavailable; TensorRT Python binding unavailable; can0/can1 DOWN; no vcan0. Board revision and JetPack version not confirmed.
- Changes: added a sanitized environment snapshot and session report; updated their indices, active backlog claim, project status and handoff. No code or device configuration changed; no package install, build, benchmark, physical CAN test or performance claim.
- Failures/limitations: no project build attempted because CMake/NVCC are unavailable. `timeout 3s tegrastats --interval 1000` yielded two valid samples and exit 124 because the deliberate timeout stopped the continuous collector. Markdown LSP diagnostics unavailable because no `.md` server is configured.
- Evidence: `agent-records/environment/ENV-20261211-224804-AGX-ORIN.md`; `agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md`.
- Next: complete outstanding AGX inventory checks; seek owner approval before environment/package changes; then review CP-02/R-01 workload and interface decisions. GitHub sync and PR remain pending until verified.

## 2026-12-11 22:55 KST — AGX-01 initial inventory sync and handoff
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01, branch `sdv/AGX-01-inventory`; session 20261211-224804-KST-HEPHAESTUS-AGX-01.
- Changes: committed sanitized environment, session report and index, backlog/status, chronological entry and handoff as five scoped commits (`64c8999`, `62b49d8`, `6b9f06d`, `86e04fb`, `40606b3`). No project code or AGX configuration changed.
- Commands/results: `GIT_MASTER=1 git diff --check` passed before commits; `GIT_MASTER=1 git push -u origin sdv/AGX-01-inventory` succeeded. `gh pr create ...` created PR #1; `gh pr view 1 --json state,url,headRefName,baseRefName,isDraft` confirmed OPEN, base `main`, head `sdv/AGX-01-inventory`.
- Evidence: environment/session records linked above. Markdown LSP diagnostics could not run because no Markdown server is configured; no software build/test applies to this documentation-only inventory.
- State/limitation: PR is open and not merged/reviewed. AGX-01/CP-01 remains IN_PROGRESS pending board revision, JetPack/CUDA/driver, profiling, CAN and permissions follow-up; CMake/NVCC are unavailable. No benchmark or improvement claim.
- Next: complete missing read-only inventory; get owner direction before installing toolchain packages or changing device/network settings; then continue CP-02/R-01.

## 2026-12-11 23:00 KST — TS-CP-001 NVCC command lookup diagnosis
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01, same AGX Orin environment and branch `sdv/AGX-01-inventory`.
- Symptom: bare `nvcc --version` returned `command not found` (exit 127), initially appearing to indicate no CUDA compiler.
- Diagnosis: `cuda-nvcc-13-2 13.2.86-1` and `cuda-toolkit-13-2 13.2.2-1` are installed; executable exists at `/usr/local/cuda-13.2/bin/nvcc`; that directory is absent from active PATH. Running `PATH=/usr/local/cuda-13.2/bin:$PATH nvcc --version` returned release 13.2, V13.2.86 (exit 0). Nsight Systems 2025.6.3 and GDB 15.1 also confirmed. `can0`/`can1` use `mttcan`, both DOWN.
- Root cause: command lookup PATH omission, not missing CUDA/NVCC package. No persistent PATH, package, device or network setting changed. CMake remains uninstalled; no project build was attempted.
- Evidence: [TS-CP-001](troubleshooting/TS-CP-001-nvcc-not-on-path.md), [session report](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md), [environment snapshot](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md).
- Status/next: cause and scoped workaround verified; TS remains OPEN until intended build environment and CMake readiness are resolved. Continue missing AGX inventory; seek owner direction before persistent PATH/package changes.

## 2026-12-11 23:11 KST — AGX-01 / CP-01 read-only inventory continuation
- Actor / task: Hephaestus (OpenCode), continuation session `20261211-231150-KST-HEPHAESTUS-AGX-01-CONT`, branch `sdv/AGX-01-inventory`, source commit `34b4d19`.
- Commands/environment: confirmed PR #1 still OPEN and branch clean; checked model board-ID properties, filtered NVIDIA driver version, GPU device-node read/write access, `can0`/`can1` details, and JetPack/L4T package state. Exact sanitized outputs are in the continuation session and environment records.
- Observed: board-ID properties unavailable; NVRM release build `r595_00`; GPU control/GPU nodes readable and writable, nvmap readable/not writable; CAN interfaces use `mttcan`, both DOWN/CAN STOPPED with 50 MHz controller clocks; JetPack meta-package absent, L4T core 39.2.1.
- Root cause/decision: no new failure found; board revision/JetPack cannot be inferred from unavailable properties/package. No CAN activation, serial-number read, package install, permission change, or persistent PATH update.
- Changes: added follow-up environment/session records; updated indices, README status wording, BACKLOG, STATUS, log and handoff. No source code, benchmark or hardware configuration change.
- Limits: no physical CAN transceiver/bus evidence, no full permission audit, no CMake install/build, and no performance run. PR #1 was open at the beginning of continuation; updated records remain pending push at this log timestamp.
- Next: owner direction before package or persistent shell/device changes; then CP-02/R-01 interface/workload review. AGX-01 remains IN_PROGRESS while explicit unknowns are reviewed.

## 2026-12-11 23:18 KST — AGX inventory continuation pushed for review
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01 continuation on `sdv/AGX-01-inventory`.
- Sync: `GIT_MASTER=1 git push` succeeded. `GIT_MASTER=1 git ls-remote origin refs/heads/sdv/AGX-01-inventory` returned `324fb4efe412f40746e371b09d9f0da29566903b`; `gh pr view 1 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed PR #1 OPEN with matching head hash and base `main`.
- Contents: follow-up environment/session evidence, root README correction, status/backlog/log/handoff updates. No code or device-setting changes.
- State: review pending; AGX-01 remains IN_PROGRESS because exact board revision/JetPack and physical CAN readiness are unconfirmed, and CMake is absent. No benchmark or performance claim.

## 2026-12-11 23:20 KST — Session closeout records synchronized
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01 continuation.
- Commands/results: `GIT_MASTER=1 git push` succeeded; remote update was `324fb4e..6dd7d9a`. `GIT_MASTER=1 git ls-remote origin refs/heads/sdv/AGX-01-inventory` and `gh pr view 1 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed remote branch/PR head `6dd7d9a8820eeced3e192a6af0bb7798b671ba86`; PR #1 OPEN, base `main`. `GIT_MASTER=1 git status --short --branch` showed a clean branch; `GIT_MASTER=1 git diff --check` passed.
- Changed: session end/index, active backlog, status and handoff now reflect this continuation and verified sync. No project code or hardware configuration changed.
- Next: review PR #1; AGX-01 remains IN_PROGRESS until board revision/JetPack and physical CAN readiness are resolved or explicitly accepted as unavailable; CMake setup requires owner direction.

## 2026-12-11 23:30 KST — CP-02 / R-01 contract proposal started
- Actor / task: Hephaestus (OpenCode), session `20261211-233027-KST-HEPHAESTUS-CP-02`; source commit `b108bef`; branch `sdv/CP-02-contract-proposal`, stacked on the open AGX-01 branch.
- Context: PR #1 was confirmed OPEN. Existing requirements/system/validation/research docs had candidate periods and field lists but no complete typed workload contract, terminal-conservation rule or empirical clock-uncertainty acceptance plan.
- Changes: added [CP-02 contract proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md), linked it from README/SYSTEM-DESIGN, and updated the active backlog, status, session index and handoff. No code or device setting changed.
- Decision discipline: workload/clock choices remain PROPOSED. Payload/cost/seed/TTL/queue fields and clock API/precision require owner review or calibration. Noted SAF-01's 50 ms vs non-functional 30 ms detection-target discrepancy without selecting a value.
- Failure/limitation: attempted `git switch -c sdv/CP-02-contract-proposal` returned exit 128 because the local branch already existed; inspection found it checked out at `b108bef`, with no remote ref. No branch or existing work was overwritten. No build/test/clock calibration was run.
- Next: validate and sync a stacked PR #2 targeting `sdv/AGX-01-inventory`; keep proposal unimplemented until owner review. AGX-01/PR #1 remains open.

## 2026-12-11 23:43 KST — CP-02 proposal pushed as stacked PR #2
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 session `20261211-233027-KST-HEPHAESTUS-CP-02`.
- Changes: proposal, project links/status, session report/index, log and handoff committed on `sdv/CP-02-contract-proposal`; no code or device setting changed.
- Sync: push succeeded. `gh pr view 2 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2) OPEN at `c68aa7d`, base `sdv/AGX-01-inventory`; PR #1 remains OPEN at `b108bef` over `main`. Neither is merged.
- Verification limits: document cross-review only; `git diff --check` passed before commits. No schema tests, implementation, build, clock calibration or benchmark run. Markdown LSP is unavailable in this workspace.
- Next: owner reviews CP02-D1 through D7 and the 50 ms vs 30 ms safety detection target discrepancy. Keep all proposed fields unapproved until decisions are recorded.

## 2026-12-11 23:48 KST — CP-02 session closeout verified
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 session `20261211-233027-KST-HEPHAESTUS-CP-02`.
- Commands/results: `GIT_MASTER=1 git status --short --branch` showed a clean worktree; remote branch `sdv/CP-02-contract-proposal` matched `da0a51c`; `gh pr view 2 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed PR #2 OPEN with matching head and base `sdv/AGX-01-inventory`; PR #1 remained OPEN over `main`.
- State: proposal and session records are synced for owner review. CP-02 stays IN_PROGRESS/PROPOSED; owner decisions and implementation tests remain outstanding.

## 2026-12-12 00:36 KST — R-01 parameterized release/accounting prototype
- Actor / task: Hephaestus (OpenCode), session `20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD`; base `4b0e3f3`; branch `sdv/R-01-workload-core`, stacked on CP-02 PR #2.
- Scope: implemented caller-parameterized C++17 periodic release generation, deadline classification, exact-once terminal outcome accounting and focused standalone tests under `common-platform/`. No proposal workload values or clock source are frozen.
- TDD evidence: first compile attempt before adding the API header failed as expected (`cp02/workload.hpp` missing). After implementation, strict-warning G++ build and the test driver passed 26 checks. The documented `common-platform/` command was rerun successfully; its temporary binary was removed.
- Commands: `g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I include src/workload.cpp tests/workload_tests.cpp -o workload_tests`; `./workload_tests`; `rm workload_tests` (all from `common-platform/`).
- Limits: CMake remains unavailable and was not installed. clangd is unavailable; LSP diagnostics could not run. No JSON parsing, runtime/service integration, clock capture/calibration, physical CAN or benchmark is included. This is standalone host correctness only.
- State/next: R-01 prototype is AI-directed and parameterized under the owner's general request to continue; CP-02 fields remain PROPOSED and require review. Update records and submit stacked PR #3 for review.

## 2026-12-12 01:00 KST — R-01 prototype opened for review
- Actor / task: Hephaestus (OpenCode), session `20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD`, branch `sdv/R-01-workload-core`.
- Sync: PR #3 was created OPEN with head `a460cac`, base `sdv/CP-02-contract-proposal`; remote branch and PR head matched at verification. PR #2 remains OPEN. Review order is #1 → #2 → #3.
- Evidence: strict-warning G++ build and 26 passing standalone checks; source/test docs and session records are in the stacked PR. No CMake, runtime integration, clock measurement or benchmark run.
- Next: review prototype scope and CP-02 owner decisions; keep task IN_PROGRESS until approved schema integration and corresponding tests are complete.

## 2026-12-12 02:05–02:54 KST — CP-02 owner-approved documentation continuation
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 continuation on `sdv/CP-02-contract-proposal`, local source head `4b0e3f354baee2157393958fee7dd028d8ddf38d`.
- Context verified: `gh pr view` showed PR #1 MERGED and PR #2 OPEN against `main`, at the recorded source head. Owner-approved CP-02 directions had been provided; prior local documents still contained stale “owner review pending” wording and conflated late completions with terminal drops/expiry.
- Changes: clarified owner approval versus configurable experimental values in the contract, common-platform docs, system requirements/safety/validation plans, SDV research design and research charter; distinguished conserved terminal outcomes from potentially overlapping deadline-late completed-work metrics; recorded this continuation in session/index, status, backlog and handoff records.
- Decisions preserved: six initial periods with D=T and support for D<T/phase offsets; SI-typed synthetic signals; initial Steady/Perception Burst/Logging Burst and separate data partitions; AGX-calibrated compute costs; bounded queues; distinct deadline/freshness/TTL; newest-valid-first queued AI admission applied equally to baselines; CLOCK_MONOTONIC; synthetic 30 ms detection + 20 ms transition = 50 ms fallback targets. Numeric fixture/workload/queue/freshness/TTL values and measured clock uncertainty remain experimental inputs or unmeasured.
- Verification: `GIT_MASTER=1 git diff --check` passed; `git diff --no-index --check /dev/null <new-session-report>` produced no whitespace errors. Targeted `grep` found no remaining stale owner-review-pending or conflated deadline-miss formula in the edited contract docs. `rg` is unavailable in the environment. Markdown LSP is not configured.
- Failures/limitations: several patch attempts failed exact-context matching and made no change; files were reread before narrower edits. No R-01 code/test, build, AGX clock calibration, CUDA/TensorRT smoke test or benchmark was run.
- Sync: documentation edits remain local/uncommitted and NOT_SYNCED; no push or PR update was attempted. PR #2 remote still points to `4b0e3f3`.
- Evidence: [session report](agent-records/sessions/20261212-020500-KST-HEPHAESTUS-CP-02-CONT.md); [CP-02 contract](common-platform/CP-02-CONTRACT-PROPOSAL.md); current pointer [handoff](agent-records/handoff/LATEST.md).
- Next: continue R-01 implementation and tests under the approved contract; retain no-measurement status until empirical work is performed. Empirical AGX clock calibration precedes interpreting timing results.

## 2026-12-13 12:56 KST — R-01 contract core, tools and initial AGX evidence
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 / CP-03 prep / R-02, branch `sdv/R-01-workload-core`; merged base `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`.
- Sync: PR #2 was confirmed MERGED. Latest `main` was merged normally into R-01 at `43c4f13`, conflicts were resolved by retaining CP-02 owner-approved docs and R-01 history, and PR #3 was retargeted to `main`. No force-push. PR #3 is OPEN, MERGEABLE, head `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`.
- Changes: extended R-01 with run-scoped job IDs, phase offsets, `0<D<=T`, optional TTL expiry overflow checks, five typed terminal categories/reasons/timestamps, conservation and unique-job deadline-miss counts; retained the original test driver and added contract-negative tests. Added CMake/CTest, a deterministic modelled Virtual ECU/workload runner, a read-only clock diagnostic and a timed single-thread CPU baseline tool. Refactored the baseline CLI out of the measurement source to keep each C++ module below 250 pure LOC.
- Verification: workspace-local CMake 3.28.3/Ninja 1.11.1 configured/built with GCC 13.3.0 and strict warnings; CTest passed 2/2. Existing 26 regression checks and the new contract test driver pass. CLI help, invalid arguments, all three modeled scenarios and a valid real-time run were manually exercised. `git diff --check` passed before evidence recording.
- Clock evidence: initial AGX `CLOCK_MONOTONIC` resolution 1 ns. No-dedicated-workload read interval p50/p95/p99 128/192/224 ns and max observed 84,353 ns; local marker RTT p50/p95 8,096/8,608 ns; midpoint discrepancy max 253,028 ns. Under concurrent CPU baseline, read interval p50/p95/p99 96/128/160 ns and marker RTT p50/p95 8,064/14,720 ns. These discrepancies include IPC/scheduler asymmetry; clock uncertainty remains UNKNOWN, not a bound.
- CPU baseline: five sequential 200 ms runs, seed 7, 1,000 synthetic loop iterations/job, 44 jobs/run. All 220 jobs completed on time with no terminal loss or deadline miss. Pooled response p50/p95/p99/max 85,721/136,910/159,183/185,967 ns; pooled release-lateness p50/p95/p99/max 73,283/125,710/148,072/174,799 ns; median rate 219.932 jobs/s. A concurrent 500 ms, 100,000-iteration/job synthetic run also completed 107/107 on time; max observed response 4.512 ms. This is a CPU-only microbaseline, not calibrated application cost, multi-worker runtime, or an optimization result.
- Failures/limitations: initial CMake launch lacked the extracted `librhash.so.0` path; fixed with command-scoped workspace-local `LD_LIBRARY_PATH`, no package/system changes. Initial aggregate initializers triggered strict `-Wmissing-field-initializers`; tests were corrected. A TTL overflow fixture first reached deadline overflow and was corrected to isolate TTL validation. Markdown/CMake/clangd LSP servers are unavailable. Review agents: Oracle lanes hit usage limits; the security lane requires unavailable team mode; QA/context tasks timed out. Manual QA and CTest evidence are recorded, but independent PR #3 review remains pending.
- Evidence: [session](agent-records/sessions/20261213-024518-KST-HEPHAESTUS-R01-CONT.md); [clock bundle](agent-records/experiments/2026-12-13/RUN-20261213-AGX-CLOCK-CAL-01/manifest.json); [five-run baseline bundle](agent-records/experiments/2026-12-13/RUN-20261213-R01-CPU-BASELINE-RPT5/manifest.json).
- Next: obtain independent PR #3 review, then build the minimal multi-worker/service Virtual ECU runtime, repeat clock/instrumentation calibration with tracing-on/off, and establish matched application-level baseline before P1 optimizer/adaptive P2 work. Board revision, exact JetPack version and physical CAN readiness remain unknown.

## 2026-12-13 13:14 KST — R-01 evidence bundle and PR #3 handoff update
- Actor / task: Hephaestus (OpenCode), continuation session `20261213-024518-KST-HEPHAESTUS-R01-CONT`, branch `sdv/R-01-workload-core`, source head `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`.
- Changes: published two compact run bundles with manifests, checksums, five raw 44-row baseline traces and clock diagnostic artifacts; updated experiment/session indices, status, backlog and handoff. Five-repeat CPU results are recorded as CPU-only synthetic-loop measurements, separate from modelled Virtual ECU traces.
- Validation: both run manifests and config JSON parse; artifact SHA-256 values match their manifest entries; `git diff --check` and CTest 2/2 pass. Markdown LSP is unavailable.
- GitHub: PR #3 is OPEN against `main`, MERGEABLE, at the recorded source head. No CI checks were reported at verification. PR #3 is not merged.
- Review status: earlier review agents were inconclusive due tool usage/timeouts/team-mode availability; focused replacements are pending. Do not claim independent approval or merge until review is complete.
- Next: collect focused PR #3 reviews, push evidence/status commits normally, then proceed to multi-worker Virtual ECU/service runtime and an application-level baseline. Clock uncertainty acceptance, tracing-on/off observer cost, board revision, JetPack and physical CAN readiness remain unresolved.

## 2026-12-13 14:02 KST — PR #3 review findings fixed and pushed
- Actor / task: Hephaestus (OpenCode), R-01 review follow-up on `sdv/R-01-workload-core`.
- Findings/fixes: a terminal success/late outcome now rejects delivery at or after `ttl_expiry_ns`; shared run-ID validation caps IDs at 128 ASCII bytes and requires an alphanumeric first byte, preventing CSV formula-leading IDs; `clock_calibration` explicitly requires C++17. Added TTL-boundary and ID-boundary negative tests. Review fixes are commits `d9802a8`, `cb5a10c`, `09ccbdc`.
- Verification: CMake/CTest 2/2 passes; `clock_calibration` builds even with project `CMAKE_CXX_STANDARD=14`; `workload_runner` rejects `-formula` and 129-byte IDs; the real-time baseline still accepts a valid run ID and completes a short smoke run.
- GitHub: PR #3 is OPEN, base `main`, MERGEABLE at `09ccbdc1e079bb79fd4267e3a4c484943cd923b4`. Refreshed Deploy passes. The repository-wide Prettier job fails across 72 files; the same failure was present on merged PR #1, and main has no branch-protection required checks. No unrelated files were reformatted.
- Review status: first pass discovered these issues; focused independent re-review is in progress. Do not merge PR #3 or claim approval until review completes.
- Next: publish the current handoff/session update, finish focused review, then continue with multi-worker Virtual ECU/service queues and an application-level matched baseline. Full clock-uncertainty calibration and P1 optimizer/P2 adaptive runtime remain open.

## 2026-12-13 14:21 KST — TTL/run-ID/CMake fixes pushed to PR #3
- Actor / task: Hephaestus (OpenCode), R-01 review follow-up, branch `sdv/R-01-workload-core`.
- Findings/fixes: the accounting validator no longer accepts COMPLETED/LATE deliveries at or after the exclusive TTL boundary; tests cover exact-boundary expiry. Shared run-ID validation now caps at 128 ASCII bytes, requires an alphanumeric prefix, and is used by both CLIs, preventing oversized per-job copies and CSV formula-leading IDs. The standalone clock tool target explicitly requires C++17, verified with a CMake project defaulting to C++14.
- Verification: workspace-local CMake build and CTest pass 2/2; CLI rejects `-formula` and a 129-byte ID, accepts valid IDs, and the measured baseline smoke completes. Source-size check: `workload.cpp` 231 pure LOC, `workload_runner.cpp` 250, `realtime_baseline.cpp` 235, `clock_calibration.cpp` 192.
- Sync/CI: commits `d9802a8`, `cb5a10c`, `09ccbdc`, `bffb567` are pushed normally. PR #3 is OPEN/MERGEABLE at `bffb567`; refreshed Deploy passes, Prettier fails repo-wide as before on PR #1, and `main` has no required check protection. PR #3 remains unmerged.
- Review: focused independent reviewers are still running; initial issues are fixed, but no independent approval is claimed until those lanes finish.
- Next: finish focused review and move to multi-worker Virtual ECU/service queues plus an application-level baseline. P1 optimizer/adaptive runtime work stays gated on that baseline and observed bottleneck evidence.

## 2026-12-13 14:25 KST — Final input-boundary and build-standard fixes verified
- Actor / task: Hephaestus (OpenCode), R-01 PR #3 follow-up.
- Fixes: TTL-expired deliveries cannot be classified as Completed/Late; run-ID validation is shared by the core and both CLIs, capped at 128 ASCII bytes, and rejects non-alphanumeric first bytes; `clock_calibration` has an explicit C++17 target feature. The shared validator was moved inline to keep `workload.cpp` at 231 pure LOC.
- Verification: workspace-local CMake build and CTest 2/2 passed after all fixes; a separate build with project default C++14 successfully built the clock target as C++17. CLI rejects formula-leading and 129-byte IDs, help works, and valid modeled/measured smoke runs pass. `workload_runner.cpp` is 250 pure LOC; realtime baseline 235.
- GitHub: normal push updated PR #3 to `bffb56701c19c90b62343c8af3fa308e326e7828`, base `main`, MERGEABLE. Deploy passed; Prettier failed repo-wide across 72 files as on merged PR #1. Main has no required checks; no unrelated formatting changes.
- Review: initial findings were fixed; focused independent re-review of the new head remains pending. No approval/merge claimed.
- Next: obtain independent review, then proceed to multi-worker runtime and a matched application-level baseline. Full clock uncertainty, trace observer overhead, P1 optimizer and adaptive P2 remain open.

## 2026-12-13 20:55 KST — PR #3 independent evidence audit and checksum correction
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation; audited isolated worktree at PR head `0ae73d20611a3ba13545fcb3af0a360aa014e779`, base `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`.
- Review outcome: INCONCLUSIVE; PR #3 remained OPEN/MERGEABLE with no GitHub reviews. Goal, code-quality, security lanes returned no substantive verdict; delegated QA/context parent tasks timed out. Independent evidence subtasks found no current core accounting defect, documented deferred signal/freshness/runtime requirements, and detected a baseline manifest checksum mismatch.
- Finding/correction: `sha256sum` found manifest hashes for baseline CSVs 02–05 did not match committed file bytes. Corrected only the four hashes in the run manifest, preserving prior incorrect values in `integrity_audit`; the CSVs and measured values were not regenerated or altered. Verified config, summary and CSV 01 hashes already matched.
- Host verification: strict direct C++17 builds and both regression/contract drivers passed; `workload_runner`, `realtime_baseline` and `clock_calibration` CLI smoke ran. A 100 ms modeled Steady run reported 23/23 on-time; short host CPU smoke reported 6/6 and zero misses. `git diff --check` passed in the isolated review worktree. CMake/CTest was not rerun there because CMake/Ninja and the documented workspace-local tool directory were unavailable.
- CI/evidence gap: at audited PR head, Deploy passed and repository-wide Prettier failed on 78 files. Existing CI has no C++ build/test job. Baseline artifacts cite source commit `02117a0`; no integrated runtime or improvement claim is supported.
- Changes: corrected CPU baseline `manifest.json`; updated its `summary.md`, review report/index, session report/index, `STATUS.md`, `BACKLOG.md`, `agent-records/README.md`, `handoff/LATEST.md`, and this log. No source C++ changes, no history rewrite, and no merge.
- Evidence: [review report](agent-records/reviews/REV-20261213-204824-HEPHAESTUS-R01-PR-REVIEW.md), [session report](agent-records/sessions/20261213-204824-KST-HEPHAESTUS-R01-PR-REVIEW.md), [baseline manifest](agent-records/experiments/2026-12-13/RUN-20261213-R01-CPU-BASELINE-RPT5/manifest.json).
- Next: commit/push scoped records normally, verify refreshed live CI state, obtain an actual independent GitHub review, and add/execute C++ tests in CI before considering merge.

## 2026-12-13 21:09 KST — Focused review retries and corrected evidence recheck
- Actor / task: Hephaestus (OpenCode), continuation of R-01 PR #3 review.
- Review retries: scoped goal, core code-quality, and CLI QA reviewers returned PASS for the implemented release/accounting prototype and exercised CLI paths. Security remains INCONCLUSIVE because its required team-mode capability is unavailable. Context parent task timed out; its completed evidence subtasks identified requirements as deferred scope and found the checksum issue. Overall review remains INCONCLUSIVE and is not an approval.
- Recheck after manifest correction: `jq -e` parsed manifest/config; every `baseline-*.csv` SHA-256 now matches its manifest entry; `wc -l` shows 45 lines per CSV. The CSV data remains unchanged.
- Records: updated the review/session reports and indexes plus STATUS, BACKLOG and LATEST handoff to distinguish passed targeted lanes from inconclusive lanes. No C++ source changed.
- Next: finish scoped documentation commits/push normally; verify the live PR head/checks; do not merge until independent GitHub review is received and security/context gaps are addressed or explicitly accepted by the owner.

## 2026-12-13 21:29 KST — Context retry confirms pre-correction evidence blocker
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Context result: a focused context retry returned FAIL for the then-remote PR head `0ae73d2`: baseline manifest hashes for repetitions 02–05 did not match the committed CSVs. The scope audit found no overlooked requirement to implement the deferred signal/config, freshness, bounded-queue or service-runtime layers in this release/accounting-core PR.
- Correction/sync state: manifest-only hash correction is local commit `7bdb939`; CSVs were not changed, all five current CSV hashes match locally, and old values are preserved in `integrity_audit`. This correction and follow-up review/status commits are not yet pushed at this log entry; recheck the new remote head before closing the context finding.
- Review state: goal/core/CLI QA retries pass for their scoped checks; security remains INCONCLUSIVE because team-mode capability is unavailable; no GitHub approval exists. Overall review remains INCONCLUSIVE and PR #3 must stay open.
- Next: complete the remaining scoped log commit, push normally, verify the corrected manifest is present at the live PR head, rerun the context audit against that head, and refresh CI state. Do not merge.

## 2026-12-13 21:48 KST — Summary artifact hash corrected after pushed context review
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live state checked: PR #3 OPEN, base `6a1664f`, head `6a1916e`, mergeable with CI state UNSTABLE; no reviews. Deploy passed; Prettier failed repository-wide on 79 files. No C++ build/test CI job exists.
- Context recheck: the five CSV hashes corrected in `7bdb939` matched at head `6a1916e`, but the `summary.md` checksum was stale because the correction note modified that summary. The manifest now records the final summary hash `036ff74a9e77ac4c8e4e41d25d2772e67ab842c99a2db456f693d47dcfd51ad8`; the originally recorded and intermediate summary hashes are preserved under `integrity_audit`.
- Verification: `jq` parsed manifest/config; a loop recomputed every listed artifact SHA-256 and all seven values matched. All five CSVs remain 45 lines; no CSV or measured value changed. `git diff --check` passed.
- Records: updated status/backlog/handoff, review report/index, session report/index and experiment summary/manifest. No C++ source changed.
- Next: commit and push this follow-up normally, then verify the latest remote head and all seven artifact hashes in a fresh context review; leave PR open and unmerged. Security lane still lacks a verdict because team mode is unavailable.

## 2026-12-13 21:57 KST — Seven-artifact manifest revalidated locally
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Follow-up: updated the summary's integrity note, refreshed its manifest SHA-256, and preserved the manifest's initially recorded `summary.md` hash plus the intermediate pushed hash in `integrity_audit`.
- Verification: manifest/config JSON parse; recomputed all seven artifact hashes (config, five CSVs, summary) and all match. The five CSVs remain unchanged at 45 lines each. `git diff --check` passed.
- Sync: this correction and status/review/session/log updates are local/unpushed; latest remote PR head remains `6a1916e`. Context re-review is pending after a normal push. PR remains open/unmerged, with no independent GitHub review; security verdict remains unavailable.
- Next: push scoped documentation commits normally, verify the live PR head and checks, and have a focused context audit confirm all seven remote artifact hashes; do not merge.

## 2026-12-13 22:10 KST — Final context audit passes artifacts, finds stale status text
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live audit: exact PR head `fb64402cad7dbd22dc51f7acdc5a5e8b92cd03a7` was OPEN/UNSTABLE with no reviews. All seven baseline artifact hashes matched. The five CSV blobs were unchanged by `451acaf`. Prettier failed on 79 repository-wide files; Deploy was still in progress at this observation.
- Finding: context reviewer returned FAIL only for project tracking text: STATUS/BACKLOG/LATEST at `fb64402` still said already-pushed hash fixes were local/pending. Follow-up records now distinguish immutable audit head `fb64402` from the live PR ref and state both artifact corrections are pushed. No code or evidence artifacts changed in this follow-up.
- Review status: context artifact-verification finding is resolved and stale tracking wording has been corrected. Security remains INCONCLUSIVE due unavailable team-mode capability; no independent GitHub approval exists. Overall PR review remains INCONCLUSIVE and merge is not authorized.
- Next: confirm the pushed status/handoff wording at the current live PR head and refresh CI state; obtain independent security/GitHub review. Leave PR open.

## 2026-12-13 22:20 KST — Tracking text aligned to pushed evidence commits
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Context: audit at `fb64402` passed all seven manifest-artifact hashes, then flagged STATUS/BACKLOG/LATEST as still describing fixes already pushed in `7bdb939` and `451acaf` as local/pending.
- Correction: project status now distinguishes immutable audit head `fb64402` from the live PR reference; backlog/handoff state both artifact corrections are pushed and link mutable PR status/checks. Review/session records preserve the stale-wording finding and the INCONCLUSIVE overall review (security lane unavailable; no GitHub approval).
- No source code, raw CSV, or measured value changed. Manifest and summary corrections are present in pushed `451acaf`; all seven artifacts matched at `fb64402`.
- Next step recorded at that time: push these scoped tracking-only records normally, verify the live PR head/checks, and confirm no stale local/pending claims remain. Follow-up entry below records the eventual sync; do not merge PR #3.

## 2026-12-13 22:39 KST — Final context wording qualified by observation time
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- A context check at pushed head `6a36e48` passed the seven-artifact manifest audit and confirmed STATUS/BACKLOG/LATEST no longer claim fixes are pending. It found two historical “next push” phrases in this review report and log; they have been made time-qualified rather than presented as current state.
- The overall review remains INCONCLUSIVE: goal/core/CLI QA and artifact-integrity checks pass, but the security lane remains unavailable and GitHub has no independent approval. PR #3 remains unmerged.
- Local follow-up commits now cover status (`15f72ab`), handoff (`4fab741`), report/index (`c5cc1ef`), and session index (`3647660`); this append-only entry records the continuation. These are documentation-only; no source, CSV, or measurement changed.
- Next step recorded at this observation: push the remaining tracking-only docs normally, then check the exact live head for PR state/checks and stale current-state wording. Follow-up entry below records the outcome. Do not merge.

## 2026-12-13 22:52 KST — Final pushed-head context audit passes
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live head: `9584787285dbdc4c2f9bd66831d48f8b84fe5a0c`, PR #3 OPEN/MERGEABLE/UNSTABLE, no submitted reviews. Prettier failed and Deploy passed on this exact head.
- Evidence: independent context audit recomputed all seven baseline artifact hashes; all match the committed manifest. It found no current non-historical claim that pushed hash corrections remain local or pending. No raw CSV or measurement changed.
- Review: scoped goal, core-quality, CLI QA, and context integrity/tracking checks pass. Security remains INCONCLUSIVE because required team mode is unavailable; no GitHub reviewer approval exists, so the overall review remains INCONCLUSIVE and PR #3 stays open.
- Follow-up: this final handoff-timestamp/log update is documentation-only. Push it normally and check refreshed live PR status/CI; do not merge.

## 2026-12-13 23:12 KST — Final current-state context check passes
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live PR audit at `7ae4f351616a3994600d94edd454330d7d32c224`: OPEN, MERGEABLE, UNSTABLE, unmerged, no reviews. Prettier failed; Deploy passed.
- The isolated context reviewer confirmed the GitHub head matched the worktree, all seven manifest artifact hashes matched, CSV data was unchanged, and no current status/review/session/handoff/log claim says pushed fixes are local or pending. Dated historical next-step entries are marked as such.
- Review disposition remains INCONCLUSIVE: scoped goal/code/QA/context checks pass, but a security review could not run because team mode is unavailable and there is no independent GitHub approval. Do not merge.
- Next: archive this exact-head review observation, push the documentation-only record normally, and confirm updated PR checks/head. Preserve the repository-wide Prettier failure as existing quality debt; do not reformat unrelated projects.

## 2026-12-14 02:55 KST — SW-03 multi-worker trace analysis and evidence package
- Actor / task: Hephaestus (OpenCode), session `20261214-021959-KST-HEPHAESTUS-SW-03-CONT`, branch `sdv/SW-03-runtime`, source commit `6baac0727173b0e3387576e26bef30d84d1e376a`.
- Changes: preserved four existing AGX CSV traces unchanged; added an explicit config, SHA-256 manifest, summary, and PEP 723 NumPy/Polars analyzer. Updated project status, backlog claim, experiment index, environment index, and session/handoff records. No C++ source or device setting changed.
- Measurement result: four conditions × five repetitions × ten jobs; all 200 terminal outcomes were `LATE` against the configured 1 ms deadline. Pooled CPU-work p50 was 1,001,799 ns. EDF trace-on minus trace-off paired median response delta was +6,637 ns (+0.62% descriptive). Fixed condition order, five repetitions and missing invocation fields prevent scheduler ranking, causal overhead, or full reproduction claims.
- Reproducibility gap preserved: exact worker count, queue capacity, loop iteration input, seed, invocation argv, source dirty state and process start/end were not retained. Run status is FAIL for deadline behavior; no optimization claim. See [manifest](agent-records/experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/manifest.json) and [summary](agent-records/experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/summary.md).
- Verification: analyzer executed; BasedPyright 0 errors/0 warnings/0 notes; Ruff passed; config/manifest checks passed; all seven manifest-listed hashes passed `sha256sum -c`; `GIT_MASTER=1 git diff --check` passed. Markdown LSP was unavailable. CMake/CTest 4/4 is prior implementation-session evidence and was not rerun because C++ was unchanged. One assumed binary path returned 127 and did not indicate a source failure.
- Live dependencies checked: PR #3 remains OPEN/UNSTABLE (Prettier failure, Deploy success, no review decision). PR #4 is OPEN/CLEAN and its six reported matrix checks passed. Runtime branch/evidence was NOT_SYNCED at this log entry.
- E/E next step is blocked on approval of a concrete initial function-graph/topology/mapping API; the research document's model is proposed, not an owner-frozen interface. Runtime next step is a fully configured, randomized matched sweep with recorded clock/trace-loss data.
- Closeout at 2026-12-14 03:03 KST: analyzer has 183 pure LOC and passed the Python no-excuse audit with no violations. Git publication remains blocked because this repository has no configured author/committer identity; no Git config was changed.

## 2026-12-14 07:51 KST — SW-03 runtime review-fix verification
- Actor / task: Hephaestus (OpenCode), session `20261214-074531-KST-HEPHAESTUS-SW-03-REVIEW-FIXES`, branch `sdv/SW-03-runtime`, base remote head `34c1666a276edaa165046b2a352e20faab319f09`.
- Fresh workspace-local CMake configure/build succeeded with GCC 13.3.0, CMake 3.28.3 and Ninja 1.11.1; CTest passed 9/9. Direct runtime CLI `--help`, invalid-argument rejection (exit 2) and a two-job synthetic CSV run passed; CSV contained its header and two rows. This is surface verification, not a benchmark claim.
- Review delta includes failure-safe partial worker startup, restart/identity constraints, unique terminal-outcome accounting and timestamps, signal source/frame/validity and sequence classification, and honest evidence labeling. `HANDLER_FAILED` remains a proposed extension, not owner-approved.
- Runtime evidence correction now labels the earlier AGX scheduler diagnostic as synthetic CPU work; worker count and exact invocation settings remain unknown, and 200/200 jobs missed the configured 1 ms deadline. No performance, multi-worker, hard-real-time, WCET, physical CAN or HIL claim.
- System CMake/Ninja are absent, but shared workspace-local tools worked with command-scoped environment paths; no machine configuration changed. clangd and Markdown LSP are unavailable. `git diff --check` passed.
- Sync at this entry: local changes not yet committed/pushed. PR #5 remains open against PR #4; refreshed hosted checks are required after normal push. Do not merge without independent review.

## 2026-12-14 08:05 KST — SW-03 review fixes published
- Actor / task: Hephaestus (OpenCode), SW-03 / PR #5 continuation.
- Five focused commits were pushed normally to `sdv/SW-03-runtime`: `3f110c2` (proposed handler-failure terminal reason), `f12c740` (signal source/frame checks), `a288ea0` (runtime lifecycle/outcome accounting), `61960ac` (scheduler evidence-class correction), `2fa67b2` (verification and handoff records). No existing history was rewritten.
- PR #5 remains OPEN against PR #4 at `2fa67b28c5f7c458210d7195e544efcac851fa0d`; all three hosted C++ project checks pass. No independent reviewer approval and no merge.
- EE-02 was separately pushed at `8efcaf07bf3333bc14f533e2824c50cff2519646` and PR #6 opened against PR #4. Its local CTest was 3/3 and the 17-case mapping driver passed; hosted checks also pass on the created head.
- Next: request independent review on both PRs; keep both open/unmerged. Runtime experiment limitations and lack of performance/physical-bus/HIL claims remain unchanged.

## 2026-12-14 08:12 KST — Final published heads and checks confirmed
- PR #5 head is `79f8547692d7a936333760787ef6d157b623c4b5`; PR #6 head is `dc3c7567e98c9c7699715a70a193d4f9d5b007e8`. Both remain OPEN/CLEAN against PR #4 and all three hosted C++ checks pass on each current head.
- The latest commits after each feature commit are tracking-only synchronization updates. Independent review remains outstanding; neither PR was merged.

## 2026-12-17 21:56 KST — SW-03 durable runtime provenance completed locally
- Actor / task: Sisyphus-Junior (OpenCode), session `20261214-204700-KST-SISYPHUS-SW-03-PROVENANCE`, branch `sdv/SW-03-runtime`, base `e03d332c96f5a7e5e5d5ee20e6506b79190d00ce`.
- Changes: valid CLI runs create a private non-overwriting bundle and atomically publish fsynced `config.json` plus a RUNNING manifest before output/work launch. Normal paths fsync results and finalize PASS/FAIL with exit code, normalized-config/result SHA-256, exact argv text/hex, build/source capture timing, runtime environment/clock/affinity, trace events/loss and explicit UNKNOWN power/thermal/clock uncertainty.
- Failure/interruption: output-open failure retains a FAIL manifest and checksums. A real child-process `SIGKILL` test leaves RUNNING with null exit/end and pending trace state. Existing directories and symlink outputs are rejected without modifying prior artifacts.
- Verification: workspace-local CMake/Ninja strict build passed; focused provenance tests 5/5 and full CTest 14/14 passed. Minimal one-job tracing smoke recorded config hash `c637e176...b69f1`, result hash `18ad9088...8551`, 3 trace events and 0 trace loss. JSON parse, independent SHA-256 and 0700/0600 mode checks passed. This was functional QA, not a performance benchmark.
- Integrity: the prior AGX negative run remains unchanged; `git diff --quiet` passed for its directory and all seven current file hashes were re-read without editing. It was not reproduced, and its incomplete historical metadata remains explicit.
- Limits/sync: `clangd`/CMake LSP unavailable; diagnostics were attempted and strict compilation is the available static gate. No package/global setting/device change, AGX performance benchmark, commit, push or merge occurred. Local work is NOT_SYNCED pending lead inspection.

## 2026-12-17 22:51 KST — SW-03 deterministic multi-task contention surface completed locally
- Actor / task: Sisyphus-Junior (OpenCode), SW-03 / R-02 / R-06, branch `sdv/SW-03-runtime`, base `220db5892e55e609f2076a2958aa84d8c6033cf3`.
- Changes: schema v2 adds repeatable exact task graphs with independently varied period/deadline/phase/priority/burst/work, configurable workers/queue/trace capacity, and raw enqueue/dequeue/worker-start/work-completion/result-delivery/terminal stages. Runtime trace events carry lock order, worker and queue state plus `CLOCK_THREAD_CPUTIME_ID`; wall and thread CPU intervals are separate.
- Semantics: enqueue/dequeue/start/terminal timestamps are captured under the runtime mutex and include observer/lock overhead. Handler return remains both work completion and result delivery; no independent delivery event or delay was invented. Missing stages distinguish disabled tracing, trace loss, pre-work terminal outcomes and unexpected absence.
- TDD/verification: initial scheduler compile and CLI contention test failed because the APIs/options did not exist. After implementation, fresh GCC 13.3.0 strict build completed and focused CTest passed 4/4; full CTest passed 15/15. Deterministic barriers cover FIFO/static-priority/EDF order and ties, actual queue contention, multiworker identity/conservation, stage ordering, thread CPU versus blocked wall, and exact trace-loss accounting.
- Functional QA only: two-task simultaneous-burst fixture, workers 2, queue 2, EDF, seed 23, trace capacity 24 produced 6 released = 4 late + 2 queue-full drops, 18 retained trace events and zero trace loss. Config/result hashes `be35dc78...bf29c` / `4fa055de...dbc3` independently matched the PASS manifest; dropped rows retained checksum zero. This is not an AGX performance comparison.
- Integrity/limits: the original 2026-12-14 all-late AGX run directory has no diff and its seven current file hashes were reread. No scheduler ranking, calibrated cost, tracing overhead, clock uncertainty, WCET/hard-real-time, physical CAN/HIL or independent delivery-latency claim. No package/system/device change, commit, push or merge; local work is NOT_SYNCED pending lead review.
- Evidence: [session](agent-records/sessions/20261217-223600-KST-SISYPHUS-SW-03-CONTENTION.md), implementation/tests under `sdv-integration/`.

## 2026-12-17 23:39 KST — SW-03 build-time source provenance drift fixed locally
- Actor / task: Sisyphus-Junior (OpenCode), SW-03 provenance review fix, branch `sdv/SW-03-runtime`, base `220db5892e55e609f2076a2958aa84d8c6033cf3`.
- Root cause and RED: source commit/dirty/time were generated only at CMake configure. A disposable clean Git fixture was configured/built, then a tracked runtime source was edited and rebuilt incrementally; the old binary manifest retained stale `source_dirty=false`, so the new focused CTest failed 0/1 as intended.
- Fix: a dependency-driven build command now regenerates the provenance header when source feeding the runtime binary changes. It preserves an unchanged-tree no-op, labels source observation as build-time rather than run-time, and emits JSON null for unavailable Git commit/dirty observations instead of inventing a commit.
- Verification: focused regression passed with clean false, edited-source true, no-Git null/null and unchanged-header timestamp coverage. Strict build passed, a repeated build reported `ninja: no work to do.`, and full CTest passed 16/16 in 14.16 s. The preserved contention test passed. Manifest excerpts are recorded in the [session](agent-records/sessions/20261217-232900-KST-SISYPHUS-SW-03-BUILD-PROVENANCE.md).
- Limits/sync: build provenance describes the repository observed when the binary was built, not later runtime state; whole-repository dirty status does not identify contributing paths. No benchmark, staging, commit, push, system setting or device change occurred. Work is NOT_SYNCED pending lead review.

## 2026-12-18 00:05 KST — SW-03 runtime evidence-integrity defects fixed locally
- Actor / task: Sisyphus-Junior (OpenCode), SW-03 / R-02 evidence integrity, branch `sdv/SW-03-runtime`, base `220db5892e55e609f2076a2958aa84d8c6033cf3`.
- RED evidence: strict scheduler compile failed for the absent shared clock API; contention CTest failed for missing trace telemetry columns; provenance CTest failed because editing `sdv-integration/CMakeLists.txt` did not refresh the generated header.
- Fix: runtime decisions, traces and runner samples use one exported `clock_gettime(CLOCK_MONOTONIC)` API. Canonical outcome terminal time is durable independently from optional trace-terminal time. CSV appends retained event sequence/enqueue order/queue depth/active-worker snapshots and trace-observed queue high-water with explicit `COMPLETE`, `TRACE_DISABLED`, or `TRACE_LOSS` completeness. Both contributing CMakeLists refresh provenance while unchanged builds remain no-op.
- Verification: strict build passed; final CTest passed 16/16 in 27.03 s; unchanged rebuild reported no work. Direct complete/disabled/loss CLI checks confirmed queue high-water 2/null/1 respectively, canonical terminal survival with trace absent, and loss count 3. Exact commands and result hashes are in the [session](agent-records/sessions/20261217-235000-KST-SISYPHUS-SW-03-EVIDENCE-INTEGRITY.md).
- Limits/sync: high-water under trace loss is only a retained-event lower bound. No AGX performance benchmark, performance claim, package/system/device change, commit, push or merge occurred. Work remains NOT_SYNCED for lead review.

## 2026-12-18 01:08 KST — SW-03 mixed and reverse-order AGX diagnostics
- Actor / task: Hephaestus (OpenCode), SW-03 / R-02 / R-06; Release binary built from clean `86dc68edc7e34e3c3e2bfc83a7943c8a496356b0`, source code in `46c96fa`, AGX Orin, GCC 13.3.0. Other project work was paused; no process or system setting was changed.
- Calibration: 3 × 100 jobs each at 10k and 100k iterations, period/deadline 10 ms, one worker, FIFO, trace on. 100k first repetition handler wall p50 340,005 ns and worker thread CPU p50 338,912 ns. These measured intervals are not constant costs or WCET. MODE_50W and temperature/frequency were point observations, not sustained telemetry.
- [Mixed run](agent-records/experiments/2026-12-18/RUN-20261218-SW03-MIXED-POLICY-W12-RPT5/summary.md): six policy/worker combinations × five rotated repetitions × 90 jobs = 2,700 conserved outcomes. All 725 backlogged decisions were FIFO-compatible, so the labels alone cannot establish a policy distinction; FIFO-W1 R1 had 31 late, all other mixed runs zero.
- [Reverse-order run](agent-records/experiments/2026-12-18/RUN-20261218-SW03-REVERSE-POLICY-W1-RPT5/summary.md): three policies × five rotated repetitions × 75 jobs = 1,125 conserved outcomes. FIFO 157/157 backlogged selections FIFO-compatible; static priority 155/155 and EDF 154/154 differed from FIFO. Priority and deadline order align, so static and EDF are not distinguished from each other.
- Verification: standalone runtime CTest 16/16; E/E CTest 10/10 before the added path-comparison harness; combined temporary source overlay including both implementation commits passed 26/26. Archive test/verification scripts and checksums passed for both runtime bundles. No PR merge, system power/clock change, physical CAN, calibrated application, scheduler ranking or causal claim.
- Limits: cyclic order, not independent randomization; `CLOCK_MONOTONIC` uncertainty, sustained thermal/frequency and host isolation unknown. Trace sampling under the runtime mutex adds unquantified overhead; `PASS` is process completion, not deadline success. Next: commit/push evidence and request independent review; design conflicting priority/deadline scenarios and trace-overhead controls.

## 2026-12-18 01:28 KST — PR #5 CI provenance fixture isolation
- PR #5 hosted run `50097888884` failed `runtime_baseline_build_provenance` because its no-Git fixture was inside the checkout and Git discovered the enclosing repository. A disposable nested-repository reproduction failed before the fix and passed with a command-scoped Git discovery ceiling; the production null-provenance assertions were preserved.
- Full delegated CI-like CTest passed 16/16, and the lead reran the actual test script under a separate enclosing Git worktree with exit 0. Canonical diagnosis and remaining hosted verification: [TS-SW-001](troubleshooting/TS-SW-001-provenance-fixture-git-discovery.md).
- Next: push the test-only fix normally and observe the new hosted check. No system configuration or experiment evidence was changed.

## 2026-12-18 02:18 KST — SW-03 deterministic three-policy conflict assertion
- Actor / task: Sisyphus-Junior (OpenCode), SW-03 / R-02 / R-06, session `20261218-021452-KST-SISYPHUS-SW-03-SCHEDULER-CONFLICT`, branch `sdv/SW-03-runtime`, base `b8bd9e0`.
- Change: minimally strengthened the existing `scheduled_order` one-worker barrier fixture. A, B, and C use a shared `CLOCK_MONOTONIC` origin with priority/deadline pairs A=1/+8 ms, B=9/+5 ms, C=3/+2 ms. The fixture checks `queue_depth() == 3` before releasing the blocker and preserves the exact FIFO/static/EDF order checks (A/B/C first respectively). No production runtime source changed.
- RED/GREEN evidence: an intentional negative-control static-priority expectation exited 1 only at the static check after pending/FIFO/EDF passed. With B-first restored, direct test execution and focused CTest passed; full workspace-local strict build and CTest passed 16/16 in 26.79 s. `runtime_baseline --help` also passed as a direct runtime-surface check. Exact command ledger and output summary are in the [session](agent-records/sessions/20261218-021452-KST-SISYPHUS-SW-03-SCHEDULER-CONFLICT.md).
- Limits/sync: no sleeps were added to the fixture and no benchmark or AGX workload was run. This establishes host policy semantics, not performance, scheduler ranking, clock uncertainty, real-time behavior, physical CAN/HIL, or a causal claim. No package/system/device change, commit, push, or merge occurred; work is NOT_SYNCED per task direction.

## 2026-12-18 06:21 KST — SW-03 exact-release batch admission completed locally
- Actor / task: Sisyphus-Junior (OpenCode), SW-03 / R-02 / R-06, session `20261218-061008-KST-SISYPHUS-SW-03-BATCH-ADMISSION`, branch `sdv/SW-03-runtime`, base `6ad25b5`.
- Root cause and change: the sorted baseline runner called scalar `dispatch` once per item, allowing an idle worker to dequeue an equal-release prefix before the full candidate group existed. Added opt-in `dispatch_same_release_batch`, which rejects mixed scheduled releases without mutation, then holds the existing runtime mutex across ordered per-item admission and notifies workers after the group. Existing duplicate, ledger, TTL, queue-capacity, terminal and trace semantics are shared; partial acceptance is returned explicitly. Scalar dispatch remains the default.
- Runner/evidence metadata: `--admission-mode per-job|same-release-batch` defaults to `per-job`; the resolved mode is in normalized `config.json`, its SHA-256, and `manifest.json`. Batch mode sleeps only to the current known group release, samples actual release per item, and never waits under the runtime lock or for unrelated unknown arrivals. README records that this is not production safety or complete asynchronous coalescing.
- TDD/verification: missing API strict compile failed as expected; missing CLI option focused CTest failed as expected. Direct batch tests then passed all 14 checks, focused CTest passed 2/2, full strict build succeeded and CTest passed 18/18 in 27.48 s. Manual help/bad-mode/default/batch CLI paths behaved as specified and produced hashed mode records. clangd was previously declined and CMake/Markdown LSPs are unavailable; warning-as-error compilation is the static gate.
- Limits/sync: the CLI use was minimal functional QA, not a performance experiment. No AGX benchmark, SIG/CAN/kernel/power or package/system change, prior evidence edit, commit, push or merge occurred. Work is uncommitted and NOT_SYNCED for lead inspection before a separately controlled paired run.

## 2026-12-18 07:58-08:07 KST — AGX CUDA runtime correctness smoke
- Actor/task: Sisyphus-Junior (OpenCode), AGX-01 / CP-01, branch `sdv/SW-03-runtime`, clean starting base `71fa73cdb71aa386cacc9cfc216a8ed3e4046c0e`.
- Change: added standalone `common-platform/tools/cuda_runtime_smoke.cu`, reproduction documentation and sanitized environment/session/run evidence. Binary output stayed under `/tmp/opencode`; records are NOT_SYNCED and no commit/push occurred.
- Commands/environment: CUDA 13.2 NVCC V13.2.86 compiled C++17 with `-arch=sm_87 -O2`; source SHA-256 `f46c5f4f...dff39`, binary SHA-256 `9a1f4c16...21265`. Exact commands and full hashes are in the run bundle.
- Observed: compile exit 0; actual kernel exit 0; 256/256 deterministic outputs matched the host reference with zero mismatches, output sum 1408, weighted sum 4375168 and matching checksum 15914093750799126659. Intentional invalid CUDA call returned error code 1 and was recognized; invalid CLI returned expected exit 64.
- TensorRT: native runtime packages and shared libraries report 10.16.2; searched `NvInfer*.h`, development packages and `trtexec` were unavailable. Python bindings were not used as native-runtime evidence. No TensorRT compile or inference occurred.
- Limits: functional correctness only. No install, persistent environment, power/clock/kernel/system/network/CAN/vehicle change, performance comparison or concurrent benchmark. NVIDIA online runtime memory docs consulted were 13.5 while installed headers/toolkit are 13.2; exact installed declarations controlled the build.
- Evidence: [run](agent-records/experiments/2026-12-18/RUN-20261218-075822-AGX-CUDA-RUNTIME-SMOKE/summary.md), [session](agent-records/sessions/20261218-075822-KST-SISYPHUS-AGX-CUDA-SMOKE.md), [environment](agent-records/environment/ENV-20261218-075822-AGX-CUDA-TRT.md).
- Next: lead inspects source/evidence and commits/pushes if accepted; do not infer performance or TensorRT inference readiness from this smoke.

## 2026-12-18 08:18-08:26 KST — CUDA smoke Oracle review corrections
- Actor/task: Sisyphus-Junior (OpenCode), AGX-01 / CP-01 review continuation, branch `sdv/SW-03-runtime`, base `71fa73cdb71aa386cacc9cfc216a8ed3e4046c0e`.
- Findings fixed: published checksum ledger depended on a temporary absolute binary path; second-allocation failure discarded cleanup status; intentional error mode accepted any CUDA error; host reference was overstated as an independent oracle.
- Source: exact `cudaErrorInvalidValue` is now required and unexpected success/other errors fail; cleanup failure after the second allocation failure returns exit 2. Post-fix source SHA-256 is `18bcb0c6...37f303`; local-only binary SHA-256 is `add0b705...dc04d0`.
- Actual AGX results: NVCC sm_87 compile exit 0; kernel exit 0 with 256 elements, zero mismatches, sums 1408/4375168 and checksum 15914093750799126659; exact CUDA error path exit 0 with code 1; malformed CLI exit 64. Values match the original actual observation, whose source/binary/manifest hashes remain recorded.
- Portability: both temporary binaries were removed before `sha256sum -c sha256sums.txt`; all six relative repository targets passed. Binary hashes remain only as `LOCAL_ONLY` manifest observations. Manifest revision 2 and continuation session record original-versus-new provenance.
- Limits/sync: functional correctness only; no benchmark, system/package/power/clock/kernel/network/CAN/vehicle change, commit, push or merge. Work is NOT_SYNCED for lead inspection.

## 2026-12-21 00:43-00:49 KST — SW-03 source-current CPU boundary retry blocked before study
- Actor/task: Sisyphus-Junior (OpenCode), SW-03 / R-06 / PERF-01, base `3883d0079f64877f0f30df7282a9e219bdd56843`, local NOT_SYNCED evidence only.
- Build/provenance: command-scoped extracted CMake/CTest configured a GNU 13.3.0 Release binary; serial CTest passed 26/26. Binary SHA-256 is `e10eb892...a958`; 74 tracked runtime/common-platform source hashes verify with aggregate `49dc8d6e...60aedc`. No install, setting change, GPU/profiler overlap, commit, or push occurred.
- Preregistration/calibration: froze 320 serial study processes across five methods, five repetitions, six offsets, nonboundary, trace, guard and p50/p95 cost controls. All 15 calibration processes passed with 180/180 unique on-time jobs and valid hashes. Fresh p50/p95 handler-wall observations are retained per task.
- Stop: the frozen gate required p95 estimate + 274,000 ns guard below each deadline. C measured p95 1,811,064 ns, so the sum 2,085,064 ns exceeded its 2 ms deadline by 85,064 ns. Zero study processes launched; p50 was not substituted and no threshold changed.
- Telemetry/safety: current 17-column decisions retained 180 selected, zero policy WAIT, and 195 NO_READY_IDLE events totaling 739,052,825 ns; all loss/clock-failure counts zero. Max sampled temperature 48.906 C and minimum available memory 60,107,997,184 bytes. Some unavailable thermal zones emitted read warnings while numeric zones populated all 30 samples.
- Evidence: [session](agent-records/sessions/20261221-004312-KST-SISYPHUS-SW03-CPU-BOUNDARY.md), [summary](agent-records/experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/summary.md), [analysis](agent-records/experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/analysis.json). No policy ranking, boundary, trace effect, causal, feasibility, WCET, schedulability or hard-real-time claim.
