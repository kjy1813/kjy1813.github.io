# Session 20261219-150000-KST-SISYPHUS-SW03-ANALYSIS-CORRECTION - Oracle correction revision 1

- Start / end (KST, UTC+09:00): 2026-12-19 15:00-15:22 KST
- Agent / platform: Sisyphus-Junior (OpenCode) / retained AGX evidence, no new workload
- Task IDs / track: SW-03 / R-06 / PERF-01 correction
- Status: REVIEW
- Base commit / branch: `0bad49614b86197daba022400a5369d055d2a747` / `sdv/SW-03-runtime`, dirty source
- Source changes: no runtime source change, commit, push, or PR; analysis-only local evidence, NOT_SYNCED

## Objective and scope

Preserve all raw and v1 artifacts while correcting Oracle-identified validation and interpretation defects: tautological conservation, absent cross-run config checks, null high-water coercion, misleading completion-rate and decision-overhead labels, pooled rather than task-C headline reporting, behavioral differences hidden by zero-miss ablations, finite-perfect-forecast lookahead scope, and dirty-source reconstruction limits.

## Red/green evidence

- RED: six focused tests failed independently before the correction. They reproduced duplicate identity replacement, semantic config mismatch acceptance, null-to-zero high-water, zero-as-measured decision overhead, unfinished-row completion counting, and hard-coded zero task misses.
- GREEN: dependency-free tests pass. Correction analysis deterministically reproduces byte-for-byte and validates every retained bundle.
- No threshold, raw result, original log, v1 `analysis.json`, v1 `summary.md`, v1 analyzer, or v1 test changed. `manifest.v1.json` preserves the original top-level manifest before its correction pointer was added.

## Corrected observations

- Per-run configured, expanded, observed, and unique identity counts agree for all 112 runs; expected/observed/unique totals are 3,360. Terminal classes, embedded/file configs, semantic configs within conditions, and config/result SHA-256 all pass.
- Dequeue and worker-start are timestamp-identical in retained rows. Revision 1 exposes the recorded zero interval but reports decision overhead as unavailable.
- Task C headline early misses/response p99 ns: FIFO 50/36,258,750; static 35/28,316,937; batch EDF 30/28,370,231; per-job EDF 14/28,339,536; release-aware EDF 0/14,274,338; cost/slack 0/17,873,700. Pooled p99 remains diagnostic only.
- Zero misses did not imply equal behavior: cost/slack estimate 0.8 was `ACB` 30/30; estimate 1.2 was `CBA` 30/30. Both 0.5 ms lookahead endpoints had 18/90 misses and `BCA` 30/30 under perfect finite known forecasts.
- Trace-off queue high-water is null. Completion rate is explicitly completed rows over release-to-final-completion drain.
- Every one of 12 originally hashed source files still matched and was snapshotted. This is only the hash-covered subset, not a complete rebuildable dirty tree.

## Verification and handoff

- `python3 test_analysis_core.py`: pass after recorded RED.
- `python3 test_retained_analysis.py`: pass against the full retained archive.
- Deterministic analysis compare: pass.
- Correction, source-snapshot, original artifact, and all 115 raw-result checksum audits: pass.
- Full runtime CTest: 26/26 pass in 31.01 seconds; no runtime source was edited.
- Python no-excuse audit: no violations. Python LSP remains unavailable by prior installation decision.
- Evidence: [correction](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/corrections/rev-001/README.md), [analysis](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/corrections/rev-001/corrected-analysis.json), [manifest](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/corrections/rev-001/manifest.json).
- Lead should use revision 1 only and retain all non-causal, diagnostic-p99, finite-perfect-forecast, thermal/clock, admission, and source-subset limitations.

## Failed helper attempts

- The first source-snapshot copy used a project-root-relative destination and failed before copying; its empty directory was removed, then the full experiment-relative copy passed all 12 hashes.
- The first final readout one-liner had shell quoting errors and caused a broken pipe; the analyzer itself had already passed deterministic comparison. A simpler readout then printed 112/112 strict runs, `3360 3360 3360` job counts, null trace-off high-water/decision overhead, and `ACB` versus `CBA` orders.
