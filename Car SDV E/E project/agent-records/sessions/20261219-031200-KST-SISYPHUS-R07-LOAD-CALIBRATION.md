# Session 20261219-031200-KST-SISYPHUS-R07-LOAD-CALIBRATION

- Start/end: 2026-12-19 03:12-03:24 KST.
- Actor/platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin.
- Task/track: R-07 / R-02 / SW-03 exploratory load calibration.
- Base/branch: `5402a9d54224c952b10cb1b99a61f0e4667fad9c` / `sdv/SW-03-runtime`; pre-existing dirty worktree retained.
- Status: `EXPLORATORY_COMPLETE_PARTIAL_TARGET_COVERAGE` / NOT_SYNCED.

## Work and observations

| Phase | Executions | Outcome |
|---|---:|---|
| Read-only preflight | process inventory, memory, MODE_50W, Nsight version, two-second telemetry | No intentional competing benchmark; GPU 0%; max point temperature 49.625 C; about 61 GB available; MODE_50W. |
| Preregistration | JSON validation and SHA-256 | Frozen before workload; 50 Hz unchanged; serial/time/memory/temperature/error stops recorded. |
| GPU profiler off | 1 host control + 8 initial + 2 allowed 90% adjustments | All exits 0, all telemetry exits 0, no release lateness above 20 ms; all attempts preserved. |
| GPU profiler on | 8 selected conditions, 96 kernels | 10/30% close; 60% only 45-46% union; adjusted 90% only 70/78% with one >20 ms kernel each. |
| CPU controls | host control, compute, memory on CPU 11 | All 36 periods completed with zero deadline overruns; compute and memory activity are distinct; control activity mismatch documented. |
| CLI QA | help plus malformed CPU mode | Help rendered; malformed mode exited the expected 64 and raw stderr/meta are preserved. |
| Analysis | read-only SQLite/CSV analyzer and unit test | Interval-union test passes; deterministic JSON generated from 96 profiler kernels. |

## Safety and limits

No install, package, security, kernel, power, clock, container, network, CAN, 50 Hz gate, commit, push, or global setting change occurred. Every workload condition was independently serial; only its telemetry observer ran concurrently. One-second cooldowns separated conditions. The 80 C, 8 GiB, 10-second, CUDA, telemetry, and period rules never stopped the campaign. Peak parsed campaign temperature was 49.562 C; MODE_50W and zero swap use were unchanged.

Nsight process-tree scheduling was neither requested nor needed for device kernel union. The known missing-scheduler issue was not repeated or bypassed. Device intervals do not identify CPU scheduled intervals. No CPU-on-CPU overlap, CPU/GPU overlap, causal interference, physical DRAM traffic, clock alignment, profiler overhead, thermal stability, WCET, hard-real-time, production, or vehicle-safety claim is made.

## Evidence and handoff

- Run summary: `../experiments/2026-12-19/RUN-20261219-031200-R07-LOAD-CALIBRATION/summary.md`.
- Frozen config: `preregistration.json`; exact sanitized commands: `commands.md`.
- Derived data: `gpu-analysis.json`, `cpu-analysis.json`; public compact raw: `raw/`.
- Raw profiler reports/SQLite and nine original console streams containing local paths remain local-only, with 25 sizes/checksums in the manifest/analysis. Sanitized public copies contain no private filesystem path.
- The lead can use the 10/30% candidates as narrow exploratory starting points. The 60/90% mappings are not calibrated across profiler modes and should not be treated as achieved targets. A future study needs a separately frozen stability/repetition design, not replacement of these results.

No shared index, prior run, other agent session, troubleshooting record, status, backlog, log, handoff, commit, push, or PR was modified by this session.
