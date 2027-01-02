# Session 20261218-124746-KST-SISYPHUS-R07-OVERLAP-CORRECTION

- Start / end (KST, UTC+09:00): 2026-12-18 12:47:46-12:57:35
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / existing AGX Orin workspace / preserved R-07 evidence
- Task IDs / track: R-07 / SW-03 scientific-record correction
- Status: REVIEW
- Base commit / branch: `2ed72b2bfa0b49329b5065e95d243b8597234865` / `sdv/SW-03-runtime`; pre-existing dirty worktree retained
- Source changes: append-only correction analyzer/tests/records and tracking-document correction; no commit or PR
- Objective: supersede the invalid overlap proof without rerunning workloads or replacing raw/derived original files

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 12:47 | Inspected runtime trace and baseline export boundaries | 0 | `work_completion_ns` precedes terminal trace; trace samples monotonic wall before thread CPU time |
| 12:49 | Audited all preserved CPU rows | 0 | 2,151/2,880 thread-CPU deltas exceed work wall; 1,167/2,880 exceed trace wall |
| 12:50 | Ran failing-first correction test | 1 expected | Missing correction API reproduced before implementation |
| 12:51 | Ran focused correction test after implementation | 0 | alignment rejection, common-offset envelope, mapped bounds, and p99 order statistic pass |
| 12:52 | Ran post-hoc analyzer on preserved SQLite/CSV | 0 | 2,560 launch bounds across 16 intervention runs; execution overlap UNPROVEN |
| 12:56 | Re-ran analyzer and compared output hashes | 0 | `corrected-analysis.json` and `per-launch-bounds.csv` were byte-deterministic |
| 12:56 | Ran no-excuse policy and in-memory syntax compilation | 0 | no violations in three Python files; all three compiled |

## Technical decisions and alternatives

The original thread-CPU proof cannot be repaired by changing the wall endpoint from work completion to terminal trace. Both trace events sample monotonic wall before thread CPU time, leaving the terminal CPU sample outside the recorded wall endpoint by an unbounded retained delay. Numeric clipping would invent a bound. Revision 1 therefore reports overlap as UNPROVEN and publishes only post-hoc profiler-to-monotonic device envelopes under explicit constant-offset and ordered-pairing assumptions.

The original `summary.md`, `analyze_overlap.py`, `overlap-analysis.json`, manifest, raw CSVs, and profiler files are preserved. A new root correction notice and `corrections/rev-001/` supersede the interpretation without changing those bytes.

## Problems and failed attempts

- The first exploration report repeated the old thread-time argument. Direct source and row-level checks refuted it.
- Nsight SQLite contains CUDA/process metadata but no scheduler/context-switch table. The original preregistered scheduled-on-CPU overlap gate is recorded as not passed.
- `basedpyright` is not installed because installation was previously declined; Markdown has no configured LSP. No install was attempted.

## Verification

- `python3 test_corrected_overlap.py`: pass.
- `python3 analyze_correction.py`: pass using preserved evidence only; no GPU execution.
- Determinism: rerunning the analyzer preserved SHA-256 `e913fb9a...a1168` for `corrected-analysis.json` and `d7260564...74d` for `per-launch-bounds.csv`.
- Original manifest audit from analyzer: 340 artifacts, zero mismatches.
- Python policy audit: no violations in three files.
- In-memory Python compilation: three files compiled.
- LSP diagnostics: unavailable for Python and Markdown as described above.

## Results and limitations

The original 8/8 GPU-memory and 2/8 GPU-compute overlap counts are superseded. No corrected execution-overlap pair count or margin is supportable; actual CPU/GPU execution overlap is UNPROVEN. The 2,560 post-hoc launch envelopes are auditable but do not upgrade the preregistered profiler gate.

The frozen effect result is unchanged: both arms are positive in 5/8 blocks; compute median relative p99 is +1.23% and memory +0.16%, below the 7/8 and 5% thresholds. Adaptive remains blocked and no adaptive run occurred.

## Handoff and sync

Lead reviews `LATEST-CORRECTION.md`, correction revision 1, per-launch CSV, tests, and checksums. Do not cite the superseded overlap counts or treat post-hoc envelopes as original-gate evidence. Status: NOT_SYNCED; no commit, push, install, global setting, or GPU run occurred.
