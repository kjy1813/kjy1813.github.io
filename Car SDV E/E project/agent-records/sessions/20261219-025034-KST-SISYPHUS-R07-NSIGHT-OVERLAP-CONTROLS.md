# Session 20261219-025034-KST-SISYPHUS-R07-NSIGHT-OVERLAP-CONTROLS

- Start / end: 2026-12-19 02:50:34-03:08 KST (UTC+09:00)
- Agent / platform: Sisyphus-Junior (OpenCode) / Jetson AGX Orin
- Task IDs / track: R-07 / R-02 / SW-03 / P2
- Status: BLOCKED / NOT_SYNCED
- Base commit / branch: `5402a9d54224c952b10cb1b99a61f0e4667fad9c` / `sdv/SW-03-runtime`; pre-existing dirty worktree retained
- Source changes: compact run bundle, session/troubleshooting records, and tracking updates only; no commit, push, or PR
- Objective: determine whether extracted Nsight Systems 2026.3.1 can retain CUDA kernels, NVTX ranges, and actual CPU scheduled intervals for a bounded direct process without installation or security-setting changes.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit / outcome | Observation |
|---|---|---|---|
| 02:50 | Read project, performance, research, prior R-07 correction, and execution-record rules | PASS | Prior overlap counts were already superseded because scheduler records were absent and thread-CPU samples were misaligned. |
| 02:56 | Invoked the previously recorded extracted-profiler path | 127 | That temporary path no longer existed; the same extracted 2026.3.1 package was found under another local-only temporary directory. No install occurred. |
| 02:57 | `nsys --version`; `nsys status -e`; read-only perf/security-state checks | 0 | Process-tree CPU profiling reported `OK`; system-wide reported `Fail`; root disabled; paranoid level 2; `perf_event_open` reported `OK`. No setting changed. |
| 02:58 | Inspected installed `profile --help=trace` and `--help=fork` | 0 | `--cpuctxsw=process-tree` is available with `--sample=none`; direct launch avoided fork-before-exec. |
| 02:55 | Strict CUDA 13.2 C++17 build of the temporary control | 0 | The exact source is published; the verbatim compile transcript was not retained, so the run summary labels its command as an equivalent reconstruction. |
| 02:55 | One unprofiled direct execution | 0 | Both 50 ms CPU phases completed, sample was `32.0001`, and application elapsed time was 330,228,839 ns. |
| 02:55 | One Nsight execution with CUDA/NVTX/OSRT, process-tree CUDA/context switches, no CPU sampling, SQLite export | 0 | Workload completed with sample `32.0001`; report and SQLite export were generated. Application elapsed time was 305,939,133 ns. |
| 02:56-03:03 | Read-only Python `sqlite3` extraction and SHA-256 audit | PASS | Two kernels and four NVTX events exist, but `SCHED_EVENTS` does not. Trace diagnostics report failed context-switch configuration and absent scheduling information. |
| 03:03 | Compared published source with actual temporary source | PASS | Byte-identical; SHA-256 `2c60fa...4bbc8`. |

## Technical decisions

The negative phase synchronized its kernel before CPU work. The positive phase launched the same kernel before CPU work. Nonempty actual scheduler rows were mandatory for classification. NVTX range intersection, OS runtime inference, application core observations, and thread CPU deltas were intentionally rejected as substitutes for CPU scheduled intervals.

Only one unprofiled/profiled fixed-order pair was allowed. Its elapsed values are retained descriptively and are not an overhead estimate. No workload repetition, campaign, tuning, or adaptive run followed the result.

## Problems and failed attempts

- The original temporary profiler path was absent. The existing extracted binary at another local-only path was used without installation.
- A `/usr/bin/time` wrapper attempt exited 127 before launching the workload; it is not counted as an execution.
- The standalone `sqlite3` executable was unavailable. Python standard-library `sqlite3` performed read-only extraction.
- Context7 documentation lookup was quota-blocked. Installed 2026.3.1 CLI help and profiler-produced metadata governed this run; no unchecked external API claim is required for the result.
- `.cu`, Markdown, and text LSP diagnostics are unavailable; JSON LSP is also unavailable because the configured server is not installed. Strict NVCC compilation and explicit JSON/checksum validation are used instead.

## Verification

- Actual application execution: unprofiled 1/1 exit 0; profiled 1/1 exit 0.
- Output guard: both executions returned `sample=32.0001`; both CPU phases lasted at least 50 ms.
- Trace inventory: CUDA kernels 2, NVTX events 4, CUDA runtime APIs 15, OSRT APIs 1,954, diagnostic events 24, profiler-overhead rows 45.
- Required scheduler evidence: `SCHED_EVENTS` absent; acceptance failed.
- Source provenance: published and executed source are byte-identical.
- Raw local-only hashes: report `655205c0...4697`; SQLite `df4060b4...abd3`; binary `a476779d...0d82`.

## Results and limitations

The positive CUDA kernel intersects its intended host NVTX range for 13,427,510 ns; the negative CPU NVTX range starts 46,690 ns after the negative kernel ends. These establish the control's annotation/kernel construction, not actual CPU scheduling. The profiler itself records:

> Unable to configure the collection of CPU IP/backtrace samples, context switch data, or event sampling data. Try the 'nsys status --environment' command to learn more.

> Scheduling information is absent. The thread activity is deduced based on OS runtime libraries traces. This is inaccurate and does not take into account asynchronous interrupts and exception faults.

Actual CPU/GPU execution overlap remains **UNPROVEN**. The acquisition status is `FAIL_SCHEDULER_DATA_ABSENT`; R-07 remains blocked. The exact reason process-tree status reports `OK` while collection fails is unresolved and tracked in TS-SW-002.

## Handoff and sync

- Evidence: [run summary](../experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/summary.md), [analysis](../experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/capture-analysis.json), [TS-SW-002](../../troubleshooting/TS-SW-002-nsight-process-tree-scheduling-absent.md).
- Raw profiler data remains local-only because it contains private path, user, host, and process metadata.
- Next: owner/lead decides whether to authorize a separately preregistered privileged/system-wide collection path or accept scheduler collection as unavailable. Do not rerun under the same known-failing configuration or cite NVTX as CPU scheduling proof.
- Sync: NOT_SYNCED; no commit, push, or PR requested.
