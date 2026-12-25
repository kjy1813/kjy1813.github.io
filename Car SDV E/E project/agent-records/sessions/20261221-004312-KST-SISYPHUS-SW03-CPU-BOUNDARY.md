# Session 20261221-004312-KST-SISYPHUS-SW03-CPU-BOUNDARY

- Start / end: 2026-12-21 00:43-00:49 KST
- Agent / platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin
- Task IDs: SW-03 / PERF-01
- Status: BLOCKED at frozen feasibility gate / local `NOT_SYNCED`
- Base: `3883d0079f64877f0f30df7282a9e219bdd56843`, dirty evidence worktree; tracked runtime/common-platform source clean relative to HEAD

## Objective and execution

Preregister and run a finite serial CPU-only comparison over EDF per-job, EDF batch, fixed guard, release EDF, cost/slack, six requested offsets, a nonboundary control, valid guard/cost ablations, and trace controls using source-current no-ready telemetry. No installation, system setting change, GPU/profiler workload, commit, or push occurred.

The supplied scoped CMake/CTest tools configured and built a Release binary with GNU 13.3.0. Serial CTest passed 26/26. The exact binary and 74 tracked contributing source files were hashed before calibration. The frozen order contained 320 study processes plus 15 calibration processes.

All 15 calibration processes passed with 180/180 unique on-time terminal jobs and valid hashes. The preregistered p95 feasibility gate then stopped the campaign before study: C p95 1,811,064 ns plus guard 274,000 ns equals 2,085,064 ns, 85,064 ns beyond C's 2 ms deadline. No threshold or main estimate was changed and no policy process was launched.

## Evidence and verification

- Binary SHA-256: `e10eb8927519032d3aa09b09ecea6475fa811e55b6809669a7bff2880ff5a958`.
- Tracked source aggregate: `49dc8d6e285dbfea7a300db6eeaeedcd7d40ec9da44d7463c90ebcc72660aedc`; 74/74 source hashes verify.
- Raw calibration: 60/60 config/result/decision/manifest artifacts verify via `raw-sha256.txt`.
- Telemetry: 720 trace events, 180 selected dispatches, zero policy waits, 195 no-ready idle events / 739,052,825 ns; all loss and clock-unavailable counts zero.
- Safety: max 48.906 C, minimum available memory 60,107,997,184 bytes, no runtime/GPU/profiler process at closure. Unreadable thermal zones emitted warnings but numeric zones populated all 30 samples.
- Python syntax and no-excuse audit passed; basedpyright was unavailable under the previously declined installation decision.
- Evidence: [summary](../experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/summary.md), [analysis](../experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/analysis.json), [manifest](../experiments/2026-12-21/RUN-20261221-004312-SW03-CPU-BOUNDARY/manifest.json). The preregistration remains local because its frozen command provenance contains private absolute tool paths.

No policy ranking, boundary, trace effect, causal, feasibility, WCET, schedulability, or hard-real-time claim is supported. Lead review should decide whether a future, newly preregistered workload uses lower fixed work, a wider C deadline, or a cost rule that does not require p95 plus guard below 2 ms; this archive must not be continued.
