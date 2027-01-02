# Session 20261220-013722-KST-SISYPHUS-SW03-BLOCKING-BOUNDARY

- Start / end: 2026-12-20 01:37-01:57 KST
- Agent / platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin
- Task IDs: SW-03 / R-06 / PERF-01
- Status: BLOCKED partial / local `NOT_SYNCED`
- Base / source: `0bad49614b86197daba022400a5369d055d2a747`, dirty

## Objective and execution

Preregister and execute a short serial CPU-only nonpreemptive blocking-boundary sweep with exact offsets, calibration, ordinary and release-aware dispatch configurations, negative/trace controls, guard/estimate ablations, terminal conservation, and separate no-ready versus intentional-wait telemetry. No GPU, install, system setting, code change, commit, push, or other benchmark was launched. A preexisting idle `iperf3` server was observed and left untouched.

The frozen order contained 276 processes. Nine calibration processes passed, then 80 study processes passed. Process 81 failed closed before jobs because the frozen 120% C estimate plus guard exceeded C's deadline; the predeclared stop left 195 processes unattempted. The first launcher and first selector attempts failed before outcomes because of script bugs; both failures are retained, and only narrow pre-outcome fixes were made.

## Results and blockers

Calibration selected nearest A/B/C candidates 176k/416k/264k iterations with medians 0.919/1.936/1.106 ms, materially above the 0.619/1.446/0.828 ms targets. Study actual handler medians shifted to 0.695/1.653/1.043 ms. No workload parameter was retuned.

The retained 1,440 jobs conserved all terminal outcomes: 1,242 on time and 198 late. Main ordinary methods showed C misses through the requested sweep; fixed guard changed from 0/6 misses through 0.274 ms to 6/6 at 0.4 ms and 3/6 at 0.8 ms. All 5 ms controls had zero misses. These are one-repetition descriptions only.

The actual binary emitted the old 15-column decisions schema, with no `NO_READY_IDLE` rows or manifest fields, despite current dirty source containing that telemetry. No-ready is therefore unavailable, not zero. This stale binary/source mismatch and the predeclared process-81 stop block the requested several-repetition complete matrix.

## Verification and evidence

- `runtime_baseline --help` and binary SHA-256 capture passed; runtime binary remained `ef6fff50...051487` before and after.
- Analysis RED/GREEN covered floor-index quantiles, deadline classification, missing blocker timestamps, and missing no-ready schema; 4/4 pytest tests pass.
- Python compilation and no-excuse audit pass. Python LSP was unavailable by prior declined installation decision.
- Analyzer validates all 81 attempted bundles: exact config/admission/offset/work/estimate mapping, hashes, and conservation. The 360-entry raw checksum audit passes.
- Final `archive-sha256.txt` verification passes for all 36 top-level control and analysis artifacts; all nine new project-record links resolve, the retained binary hash matches, and no `runtime_baseline` process remains.
- Peak sampled temperature 49.750 C; minimum available memory about 59.5 GB; no safety threshold fired. No runtime process remained.
- CTest was not rerun because `ctest` was not on this session's PATH and runtime source was not changed. The user-provided prior 26/26 result is not relabelled as this session's execution.
- Evidence: [summary](../experiments/2026-12-20/RUN-20261220-013722-SW03-BLOCKING-BOUNDARY/summary.md), [analysis](../experiments/2026-12-20/RUN-20261220-013722-SW03-BLOCKING-BOUNDARY/analysis.json), [preregistration](../experiments/2026-12-20/RUN-20261220-013722-SW03-BLOCKING-BOUNDARY/preregistration.json).

No causal superiority, scheduler ranking, WCET, feasibility, hard-real-time, or guarantee claim is supported. Records remain local-only and contain private absolute argv paths; sanitize before publication.
