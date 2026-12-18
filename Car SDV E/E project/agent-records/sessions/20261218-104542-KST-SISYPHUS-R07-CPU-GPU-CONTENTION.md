# Session 20261218-104542-KST-SISYPHUS-R07-CPU-GPU-CONTENTION

- Start/end (KST, UTC+09:00): 2026-12-18 10:45-10:58 KST.
- Agent/platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin.
- Task/track: R-07 / SW-03 / P2 interference characterization.
- Status: REVIEW / NOT_SYNCED.
- Base/branch: `2ed72b2bfa0b49329b5065e95d243b8597234865` / `sdv/SW-03-runtime`; source intentionally dirty and hashed for the run.
- Original objective (superseded by the validity addendum): execute one bounded serial CPU-only, CUDA host-control, GPU-compute and GPU-memory pilot with identical EDF CPU work, an attempted overlap check, differentiated timing and raw external telemetry. Do not implement adaptation before interference evidence.

## Actual work and observations

| Time KST | Action | Exit / observation |
|---|---|---|
| 10:45 | Inspected baseline, CUDA 13.2 headers/tool, TensorRT inventory and telemetry conventions; claimed R-07 | Context7 CUDA query was quota-blocked; installed 13.2 headers govern. TensorRT headers and `trtexec` remain absent. |
| 10:49 | Added analysis RED test | Import failed because the analysis module was absent, establishing the missing capability. |
| 10:51 | CUDA compile with extra `-pedantic -Werror` | Failed because NVCC-generated CUDA headers/stubs use GCC-style line directives; no workload ran. Repository-standard `-std=c++17 -arch=sm_87 -O2` compile then exited 0. |
| 10:52 | Workspace-local CMake/Ninja Release build and full CTest | Build exit 0; 19/19 tests passed in 27.52 s. CUDA and pilot help/error paths passed. Python no-excuse audit passed. |
| 10:54 | Ran `runtime_contention_pilot.py` once into the indexed run directory | Overall exit 0. CPU processes 4/4 exit 0; GPU processes 3/3 exit 0; deliberate telemetry termination `-15` for 4/4. No other benchmark intentionally started. |
| 10:55 | Original audit, superseded by addendum | CPU/GPU row counts were present; submit-to-slot-sync intersections were initially mislabeled as overlap. GPU-memory had one C deadline miss. |
| 10:56 | Found suffix-free `GR3D_FREQ N%` parser gap | Added regression fixture; test failed on missing GR3D p50, then passed after independent utilization parsing. Regenerated analysis/hashes only; no workload rerun. |
| 10:58 | Integrity and process audit | 40 artifact hashes matched; no runtime/GPU/tegrastats process remained. EMC and GPU/EMC frequency absent from raw telemetry and reported unavailable. |

## Technical decisions

The existing CPU runtime remains unchanged. A separate CUDA process avoids conflating GPU submission with the user-space EDF scheduler and lets both processes share host `CLOCK_MONOTONIC` for overlap checks. CUDA events measure device intervals independently. Two in-flight streams are bounded; host-control submits only events and launches no kernel. The pilot uses the already recorded EDF same-release CPU graph and is deliberately one serial run because the request prohibits repeated smoke and asks for a controlled pilot before adaptive work.

## Verification

- CUDA 13.2 NVCC compile for `sm_87`: pass with repository-standard flags.
- Python analysis RED then GREEN; no-excuse audit: pass.
- Strict Release build: pass; CTest 19/19 pass.
- Direct pilot: pass with actual CUDA compute and memory kernels; final device samples compute `0.0334255`, memory `1`.
- Raw evidence: 4 x 90 CPU rows, 3 x 160 GPU rows, 38 external telemetry samples, all configured exits and checksums retained.
- No `.cu`, Python, CMake or Markdown LSP was available; NVCC, Python compilation/audit, CMake build/CTest and direct execution are the applicable gates.

## Results and limitations

The original overlap interpretation is withdrawn by the addendum below. GPU-memory differs in device event and host sync duration and produced one miss in this run, but device execution overlap remains unproven. The run does not establish causation, significance, a stable bottleneck or a reason to implement adaptation. EMC, GPU/EMC frequency and clock uncertainty are unavailable. See the [corrected run summary](../experiments/2026-12-18/RUN-20261218-105442-R07-AGX-CPU-GPU-CONTENTION-PILOT/summary.md).

## Handoff and sync

Lead should verify the source, raw run, hashes and limitations, then decide whether replicated/randomized characterization is warranted. Do not implement an adaptive controller from this pilot alone. No commit, push or PR was performed by request; status is NOT_SYNCED.

## Validity correction addendum

Later review on 2026-12-18 invalidated the original acceptance interpretation. The original raw files and superseded derived analysis remain preserved. Correction revision 1 verifies exact CPU identities/statuses and exact GPU sequences/status/config, but reclassifies submit-to-slot-sync intersections as host slot bookkeeping and device execution overlap as `UNPROVEN`. CUDA event durations cannot provide host-aligned absolute device intervals.

The configured GPU target was 400 Hz. Achieved host release rates were 400.018 Hz for host-control, 400.014 Hz for GPU-compute, and 298.740 Hz for GPU-memory. GPU-memory accumulated 12,253,454,610 ns release lateness and had 158 releases more than one period late. `tegrastats` lacks monotonic workload-window alignment and cannot support condition comparison. The failing-first strict fixture, focused CTest, Python no-excuse audit, full CTest 19/19, 48-entry manifest audit, and 23 immutable raw/config/log hashes pass. Direct CLI QA reports validation true, device overlap UNPROVEN, 298.740 Hz and 158 overruns; usage paths exit 64. No workload was rerun, and no performance conclusion or adaptation decision is supported. See [correction revision 1](../experiments/2026-12-18/RUN-20261218-105442-R07-AGX-CPU-GPU-CONTENTION-PILOT/corrections/rev-001/README.md).
