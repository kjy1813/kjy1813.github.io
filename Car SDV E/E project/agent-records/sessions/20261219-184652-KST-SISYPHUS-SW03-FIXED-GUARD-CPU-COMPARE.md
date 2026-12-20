# Session 20261219-184652-KST-SISYPHUS-SW03-FIXED-GUARD-CPU-COMPARE

- Start / end: 2026-12-19 18:46-19:00 KST
- Agent / platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin
- Task IDs: SW-03 / R-06 / PERF-01
- Status: REVIEW / local `NOT_SYNCED`
- Base / source: `0bad49614b86197daba022400a5369d055d2a747`, dirty; frozen relevant source snapshot and binary checksum retained

## Objective and execution

Execute the preregistered limited serial CPU-only comparison requested after fixed-guard and decision telemetry closure: per-job EDF, batch EDF, fixed-guard, release-EDF, and cost-slack, with phase, guard, jitter, cost-estimate, and bounded trace controls. No GPU, other benchmark, install, setting change, commit, or push was launched.

- Prevalidation: current CLI help exposed all modes; fixed-guard valid one-worker batch produced complete decisions, while lookahead 499,999 ns / guard 500,000 ns exited 2. Correct workspace-local CTest passed 26/26 in 31.44 s.
- Calibration: three isolated five-repeat batch-EDF processes passed. Fifty handler samples per task froze p95 estimates A/B/C = 1,288,562 / 5,792,432 / 3,343,790 ns before policy outcomes.
- Study: 50 main, 30 ablation, and 10 trace-control synchronous processes exited 0. Together with calibration, 93/93 manifests passed and 2,850/2,850 jobs were unique, terminal, and on time.
- Telemetry: 2,730 decision events retained. The 150 trace-off jobs intentionally have no decision/queue rows, represented as null rather than zero. No trace/decision loss or unavailable clock event occurred.
- Main result: every method/phase had zero misses and full conservation. Batch policies shared `BCA` early and `BAC` late in this fixture; per-job EDF differed because exposure was partial. No ranking or equivalence follows.
- Guard ablation: guard 1 ms produced 30 bounded waits totaling 25,833,477 ns, changed order to `CBA`, and retained zero misses. Jitter and estimate endpoints also retained zero misses but are not equivalent by implication.
- Trace control: task-C trace-on minus trace-off response-median delta was positive in all five pairs, median +50.440 us and range +32.287 to +165.662 us; this is descriptive, not causal overhead proof.

## Failures and limitations

- The first CTest retry used the wrong workspace-local tool root and did not launch. The first source archive command named a nonexistent project-root CMake file and failed. Both were corrected before policy outcomes; final CTest and snapshot checksum passed.
- One read-only order helper failed with `AttributeError`; the immutable analyzer had already passed. A corrected helper produced the documented group orders.
- General no-ready idle is unavailable. Starvation is a threshold-free maximum queue-delay proxy only. Continuous thermal/frequency state, whole-host isolation, and clock uncertainty remain unknown.
- Seven manifests have equal second-resolution wall start/end strings; monotonic nanosecond durations are used instead. Five/three repeats do not support inferential confidence intervals.

## Evidence and verification

- [Summary](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/summary.md)
- [Manifest](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/manifest.json)
- [Analysis](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/analysis.json)
- Analyzer expected RED was missing module; dependency-free test, Python compile, deterministic compare, raw checksum audit, and 93-bundle integrity audit passed after implementation.
- No commit/push/PR was requested. Raw argv paths require sanitation before publication; evidence remains local `NOT_SYNCED` pending independent review.
