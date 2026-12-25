# Session 20261214-021959-KST-HEPHAESTUS-SW-03-CONT — Runtime trace analysis and evidence

- Start / end (KST, UTC+09:00): 2026-12-14 02:19:59–03:03:18
- Agent / platform / environment ID: Hephaestus (OpenCode) / Jetson AGX Orin Developer Kit / ENV-20261214-020543-AGX-ORIN-SW-RUNTIME
- Task IDs / track: SW-03, PERF-01 / SW
- Status: REVIEW; negative deadline result recorded, experiment configuration gaps remain
- Base commit / branch: source `6baac0727173b0e3387576e26bef30d84d1e376a` / `sdv/SW-03-runtime`, stacked on `sdv/SW-CI-CMake`
- Source changes (files, commit, PR): no C++ source change. Added `analyze_trace.py`, run config/manifest/summary and updated tracking docs. Work was NOT_SYNCED at the end of this analysis package; push/PR handoff is a separate follow-up.
- Objective / requirement / hypothesis: analyze the existing four-arm FIFO/static-priority/EDF and EDF trace-on/off AGX workload traces, report all terminal outcomes and quantify whether the 1 ms synthetic CPU task fits its 1 ms deadline. Do not infer scheduler or tracing benefit from this diagnostic.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 02:19–02:20 | `date`, `uname -a`, `sha256sum`, `wc -l` on retained CSVs | 0 | AGX Orin aarch64; 4 CSVs, 51 lines each including header; raw file hashes recorded in the run manifest. |
| 02:20 | `./build/sdv-integration/runtime_baseline --help` | 127 | Assumed relative binary path did not exist. This continuation did not locate or rerun the C++ binary; earlier implementation-session CLI smoke remains separate evidence. |
| 02:21–02:50 | `uv run --script analyze_trace.py` | 0 | Typed CSV analysis returned four conditions × 50 observations; all 200 terminal outcomes were `LATE`. Summary statistics and paired EDF trace deltas are in the run summary. |
| 02:32–02:45 | `uv run --with ruff ruff check --output-format concise analyze_trace.py` | Initial 1, then 0 | First check identified non-executable shebang and import whitespace; both fixed; final check passed. |
| 02:35–02:46 | `uv run --with basedpyright --with numpy --with polars --with pyarrow basedpyright analyze_trace.py` | Initial failure/warnings, final 0 | First environment lacked Polars; after installing declared temporary dependencies, dynamic `Any` leakage was removed by parsing records into typed values. Final result: 0 errors, 0 warnings, 0 notes. |
| 02:55 | `jq -e` checks for config/manifest; `sha256sum -c` over manifest artifacts; `GIT_MASTER=1 git diff --check` | 0 | Config and manifest invariants parsed; all seven artifact hashes matched; whitespace check passed. |
| 03:03 | `uv run .../check-no-excuse-rules.py analyze_trace.py`; pure-LOC measurement | 0 | No Python no-excuse violations; analysis module is 183 pure LOC. |

## Technical decisions and alternatives

- Preserve unknown run inputs as null and name the limitation rather than inferring the CLI iteration count, worker count, queue capacity, seed, source dirty state or process exit code.
- Mark the experiment `FAIL` for deadline behavior because every recorded job completed late against the recorded 1 ms deadline. This does not mean collection failed; the summary states that distinction.
- Use the template's floor-index percentile rule. The analysis keeps arm-specific metrics and reports the all-arm pooled view separately, explicitly warning that the pooled arms are not a single-config baseline.
- The raw CSVs were created earlier, at approximately 02:06 KST according to filesystem artifact times. These times do not establish the process start/end. No new hardware workload was run during this analysis continuation.
- Context7 documentation lookup was attempted before the analysis implementation but the service returned a monthly quota error. No retry was made; Polars/NumPy API documentation was therefore not independently checked in this session.

## Problems and failed attempts

- The assumed `./build/sdv-integration/runtime_baseline` path was wrong (exit 127). No source/test defect was established. C++ CMake/CTest was not rerun because this continuation changed only analysis/evidence and project documentation.
- Markdown LSP is not configured; JSON Biome and Python basedpyright LSP servers are not installed. Command-line Ruff and BasedPyright were run instead.
- Earlier in analysis, Ruff found two style issues and strict type checking found dynamic `Any` warnings. Both were fixed and the final quality commands passed; no suppression comments were added.

## Verification

- `uv run --script analyze_trace.py`: passed against the retained raw files. Per arm: 50 rows, five sub-run IDs, ten jobs each; all outcomes `LATE`. Pooled across arms: 200/200 late, response p50/p95/p99/max 1,070,838 / 1,117,182 / 1,236,496 / 1,268,999 ns; CPU-work p50 1,001,799 ns.
- EDF trace-on minus trace-off paired repetition-median response differences: +608, +14,122.5, +6,637, -2,492 and +15,649 ns; median +6,637 ns, +0.62% relative to trace-off pooled response p50. Fixed order, five repetitions and missing run metadata do not support a causal overhead or scheduler ranking claim.
- `ruff check`: passed. BasedPyright with the PEP 723 dependencies: 0 errors, 0 warnings, 0 notes. JSON shape checks, SHA-256 manifest checks and `git diff --check`: passed.
- Prior implementation-session evidence, not rerun here: CMake/CTest 4/4, runtime ASan/UBSan, GCC `-fanalyzer`, and CLI help/invalid-input/CSV smoke.
- NOT_RUN in this continuation: C++ CTest/build, a new AGX workload, randomized/matched repeats, malformed-CSV negative execution, clock uncertainty calibration, trace-loss counter capture, sustained thermal sampling. C++ was unchanged; experiment gaps require a fresh run with a complete invocation manifest.

## Results and limitations

The pooled measured CPU-work median was 1,001,799 ns, about 1.80 µs above the 1 ms relative deadline before release lateness or dispatch costs; pooled release-lateness p50 was 55,272 ns. Work cost is a plausible contributor to the all-late result, but worker/queue/loop settings and clock uncertainty were not retained, so this is not an isolated root-cause proof. Scheduler ranking and tracing overhead remain inconclusive. No calibrated application, WCET, hard-real-time or performance-improvement claim is supported.

## Handoff and sync

- Evidence: [manifest](../experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/manifest.json), [summary](../experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/summary.md), [analysis script](../experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/analyze_trace.py), [environment](../environment/ENV-20261214-020543-AGX-ORIN-SW-RUNTIME.md).
- Next: push the runtime branch and scoped records for review; repeat a randomized matched scheduler/tracing comparison with exact argv/config and a controlled sub-deadline workload sweep.
- EE-02 blocker: no concrete C++ function-graph/topology/mapping API is approved. The research design is proposed; await owner confirmation before implementing.
- GitHub sync: NOT_SYNCED at this report timestamp; no remote `sdv/SW-03-runtime` branch was present.
