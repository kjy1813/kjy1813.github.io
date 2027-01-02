# TS-SW-002 - Nsight process-tree scheduling data absent

- Status: INVESTIGATING
- First observed: 2026-12-19 02:55 KST
- Author / task / track: Sisyphus-Junior (OpenCode) / R-07 / SW
- Baseline commit / branch: `5402a9d54224c952b10cb1b99a61f0e4667fad9c` / `sdv/SW-03-runtime`
- Environment: Jetson AGX Orin, Linux 6.8.12-1021-tegra, Nsight Systems 2026.3.1.157, unprivileged process, paranoid level 2
- Related run: `RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS`

## 1. Symptom and impact

Expected: a direct profile using `--sample=none --cpuctxsw=process-tree` retains nonempty CPU scheduling rows alongside CUDA/NVTX data.

Observed: CUDA and NVTX data were retained, but `SCHED_EVENTS` is absent. The profiler records exactly:

> Unable to configure the collection of CPU IP/backtrace samples, context switch data, or event sampling data. Try the 'nsys status --environment' command to learn more.

> Scheduling information is absent. The thread activity is deduced based on OS runtime libraries traces. This is inaccurate and does not take into account asynchronous interrupts and exception faults.

Impact: actual CPU scheduled intervals and actual CPU/GPU execution overlap cannot be classified. R-07 remains blocked; host NVTX ranges cannot replace scheduler evidence.

## 2. Reproduction

Use the published bounded control and the sanitized equivalent command in the [run summary](../agent-records/experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/summary.md). The observed configuration traced CUDA, NVTX, and OS runtime events with process-tree CUDA/context-switch scope and CPU sampling disabled. The issue occurred in the one permitted profiled execution.

Acceptance check:

```text
CUDA kernel rows > 0
NVTX rows > 0
SCHED_EVENTS exists and row count > 0
```

Observed: 2 kernel rows, 4 NVTX rows, and no `SCHED_EVENTS` table.

## 3. Diagnosis

| Attempt | Hypothesis | Diagnostic | Observed result | Conclusion |
|---|---|---|---|---|
| 1 | Wrong context-switch option was used previously | Installed CLI help and capture metadata | `COLLECT_CPU_CTXSW_TRACE=true`, `COLLECTION_MODE=ProcessTree`, no CPU samples | Requested configuration is recorded correctly. |
| 2 | Process-tree CPU profiling is categorically unavailable | `nsys status -e` | Process-tree `OK`; system-wide `Fail`; `perf_event_open` `OK` | Status alone does not predict successful context-switch collection. |
| 3 | Direct launch fixes child-process association | One direct-process bounded capture | CUDA/NVTX succeed, but configuration diagnostic and missing scheduler table remain | Shell/child association is not the sufficient explanation. |
| 4 | OS runtime inference can substitute for scheduling | Profiler diagnostic and schema inspection | Profiler calls inference inaccurate; no scheduler rows exist | Rejected for overlap proof. |

Read-only state was paranoid level 2 with root disabled. No sysctl, capability, package, kernel, power, or clock setting was changed.

## 4. Root cause

Established: the profiler failed to configure context-switch collection for this unprivileged capture, even though its environment status classified process-tree CPU profiling as `OK`. The raw export therefore has no scheduler table.

Unresolved: whether the mismatch is caused specifically by a finer-grained perf permission, this Jetson kernel/package combination, or a Nsight status/collection defect. A causal root mechanism is not yet proven. System-wide collection is known to fail the status check and was not attempted because privilege/security changes were prohibited.

## 5. Resolution

No system change was authorized or applied. The run is preserved as `FAIL_SCHEDULER_DATA_ABSENT`; analysis rejects all proxy overlap proofs.

Candidate next actions require owner/lead choice:

1. Separately preregister and authorize a minimal privileged/system-wide collection on the isolated testbed.
2. Obtain vendor-supported guidance for process-tree context-switch collection on this exact Jetson/kernel/Nsight combination.
3. If neither is allowed, record scheduler overlap as unavailable and redesign R-07 claims around evidence that does not require it.

## 6. Verification

The captured metadata confirms context-switch collection was requested. Read-only SQLite inventory confirms CUDA/NVTX data and absence of `SCHED_EVENTS`. The profiler's own diagnostics corroborate the failure. No after-fix run exists, so this issue remains INVESTIGATING.

## 7. Prevention / follow-up

- Every future overlap protocol must first run a bounded scheduler-row capability gate.
- A successful process exit and CUDA/NVTX rows must never be treated as scheduler-collection success.
- Require nonempty scheduler rows before any actual CPU/GPU execution-overlap count.
- Do not repeat the same configuration without a new diagnostic hypothesis or authorized environment change.
