# Session 20261218-115127-KST-SISYPHUS-R07-CONTROLLED-REPEATED

- Start / end (KST, UTC+09:00): 2026-12-18 11:51-12:10 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / Jetson AGX Orin / existing AGX environment records
- Task IDs / track: R-07 / SW-03 / P2 SDV integration
- Status: BLOCKED; campaign `INVALID_CONTROL_GATES`; evidence NOT_SYNCED
- Base commit / branch: `2ed72b2bfa0b49329b5065e95d243b8597234865` / `sdv/SW-03-runtime`
- Source changes: campaign harness, telemetry collector, contract/analysis support and tests were dirty and recorded in preregistration; this closeout adds append-only postanalysis and project tracking. No commit, push or PR update.
- Objective: execute one frozen repeated campaign using installed tools only, preserve every valid/invalid run, and stop with either valid controlled evidence or a concrete blocker without tuning after results.

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 11:51 | Wrote preregistration and protocol before workload execution | PASS | Eight balanced blocks, common 250 Hz cadence, strict gates, serial execution and no-replacement rule frozen |
| 11:58 | Refreshed runtime provenance and ran full host tests before execution | 0 | CTest 20/20; actual runtime/GPU hashes recorded in pre-execution addendum; no competing experiment process found |
| 11:58-11:59 | Executed the finite 32-run campaign | 0 | All 32 run directories, process exits, CPU/GPU rows and receipt-timestamped telemetry retained |
| 11:59 | Finalized campaign manifest and validity | INVALID | 24 valid, 8 invalid; every invalid run was GPU-memory with a zero-overrun-gate failure |
| 12:00 | Recomputed original manifest artifact hashes | PASS | 341/341 matched; raw/config/log evidence preserved |
| 12:02-12:05 | Aggregated condition and block-paired descriptive results with NumPy/Polars and wrote append-only postanalysis | PASS | GPU-memory excluded from matched inference; valid-arm variability and one compute-arm CPU miss reported |
| 12:08 | Invoked workspace-local CTest without its extracted runtime/tool paths | Pre-test failure | `ctest` first lacked `librhash.so.0`; after adding only the library path, the nested fixture lacked Ninja. No test logic failed and no files were changed by these launch failures. |
| 12:09-12:10 | Re-ran CTest with existing command-scoped workspace-local `PATH` and `LD_LIBRARY_PATH` | 0 | 20/20 tests passed in 27.93 s, including contention analysis and campaign tests |

## Technical decisions and alternatives
The frozen campaign was not repaired after observing results. Lowering the GPU-memory rate, loosening the zero-overrun gate, replacing runs or selecting favorable blocks would violate preregistration. The maximum safe deliverable is therefore a preserved invalid campaign plus descriptive summaries of the 24 runs that passed their own gates. Device execution overlap remains unverifiable because the installed profiler is incompatible with CUDA 13.2; the non-installed compatible artifact was not used.

## Problems and failed attempts
All eight GPU-memory runs exceeded the allowed release-overrun count of zero, with 3-13 overruns each and 75 total. This is the concrete cadence blocker. The achieved aggregate rate still remained near 250 Hz, demonstrating why the separate per-release lateness gate was necessary. One GPU-compute run, `b08-p03-gpu-compute`, had one CPU deadline miss; it was retained because CPU misses were an endpoint, not a preregistered invalidity gate.

Context7 documentation lookup remained unavailable due the previously observed quota. Installed CLI help, preserved compatibility evidence and preregistered rules governed. The postanalysis command used an isolated `uv` environment with NumPy and Polars; no system package or persistent configuration changed.

## Verification
- Pre-execution full host CTest: 20/20 passed.
- Final full host CTest: 20/20 passed. Two preceding launch attempts failed before/full fixture setup because existing workspace-local library and Ninja paths were omitted; the final command restored those non-persistent paths.
- Campaign process: exit 0; 32/32 run records present; 24 valid and 8 invalid under frozen gates.
- Original finalized manifest: 341/341 artifact SHA-256 values matched.
- Postanalysis JSON: parsed successfully; summary and JSON have a separate append-only checksum file.
- Changed Markdown has no configured LSP; JSON LSP is unavailable because the previously declined Biome server is not installed. JSON syntax and evidence consistency were checked directly.
- No additional workload, smoke, profiler run or replacement experiment was performed during analysis.

## Results and limitations
Median run response p99 was 3.081 ms for CPU-only, 3.192 ms for host-control and 3.259 ms for GPU-compute. The block-paired GPU-compute minus host-control median was +40.761 us, but values ranged from -1292.260 to +1882.258 us and changed sign. These observations do not establish a stable effect. GPU-memory data diagnose cadence infeasibility only and are excluded from matched performance inference.

No causal GPU-interference, adaptive-control, ranking, WCET, hard-real-time, production or resume-grade improvement claim is supported. Telemetry receipt times do not recover internal sample instants or process attribution, and CUDA event durations do not provide host-aligned device intervals.

## Handoff and sync
Stop this campaign as `INVALID_CONTROL_GATES`. Lead review should inspect preregistration, immutable raw hashes, `postanalysis.json` and the summary. Any future campaign must use a new preregistration and run ID; it needs installed CUDA-compatible overlap tooling and a cadence demonstrated feasible for every condition before causal or adaptive work. Records remain local and NOT_SYNCED; no commit or push was requested.
