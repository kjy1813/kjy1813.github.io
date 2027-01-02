# R-07 controlled repeated campaign protocol

Frozen at 2026-12-18 11:51:27 KST before campaign execution. Parameters will not be changed after observing results. Failed or invalid runs remain and are not replaced.

Eight balanced four-condition blocks run serially. Each condition occupies each ordinal position twice across the published order in `preregistration.json`. A fixed one-second cooldown separates runs. CPU-only, host-control, GPU-compute, and GPU-memory use the same 90-job EDF same-release graph, seed, queue, trace capacity, binary, and inherited process environment. GPU conditions use one common 250 Hz target, 160 operations, two in-flight streams, and 16 MiB buffers. The target is frozen from the corrected prior pilot before this campaign; there is no calibration or post-result tuning.

Every CPU/GPU identity, terminal status, emitted configuration, process exit, achieved cadence, release lateness, and overrun is retained. Cadence validity requires achieved rate within one percent of 250 Hz and zero releases more than one period late. The campaign continues through all blocks even if a run fails a gate.

`tegrastats` lines receive a host `CLOCK_MONOTONIC` timestamp when read. Analysis clips those receipt timestamps to each CPU window from first actual release through final terminal. At least three in-window samples and no receipt gap above 100 ms are required. Receipt time does not recover the tool's internal sample instant or process attribution; missing fields remain unavailable.

Device execution overlap is preregistered as `UNVERIFIABLE_INSTALLED_PROFILER_INCOMPATIBLE`. Preserved repository evidence records that installed Nsight Systems 2025.6.3 rejects CUDA 13.2. A compatible 2026.3.1 binary is only a temporary extracted, non-installed artifact and is excluded by the installed-tools-only constraint. CUDA event durations remain device durations only and will not be converted into host absolute intervals. Host submit/sync intersections are bookkeeping, not overlap proof.

The primary CPU p99 and block-paired differences are descriptive. No causal GPU-interference, adaptive-control, ranking, WCET, hard-real-time, or production claim is allowed without device-overlap evidence and independent review.
