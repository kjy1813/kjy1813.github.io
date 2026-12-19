# Independent analysis of the 2026-12-17 SW-03 sweep

- Received: 2026-12-17 23:08 KST, through the project owner; attributed to another AI, not a statement of the owner's final technical conclusion.
- Scope: independent review of published PR #3 at `d2aef50`, PR #4 at `13995ab`, PR #5 at `220db58`, PR #6 at `0d66168`, and the 2,000 raw rows in [RUN-20261217-SW03-SWEEP](../experiments/2026-12-17/RUN-20261217-SW03-SWEEP/manifest.json). The reviewer did not independently compile the C++ code or rerun AGX experiments. This report is not a PR approval.
- Cross-check: Hephaestus independently recomputed the table below from the existing CSVs using floor-index `floor((N-1)*p)` and confirmed the supplied values. The original raw CSVs and their manifests were not changed.

| Metric (ns unless noted) | Low | High |
|---|---:|---:|
| Rows | 1,000 | 1,000 |
| Work wall interval p50 | 34,624 | 1,622,102 |
| Response p50 | 121,266 | 65,446,063 |
| Response p95 | 138,039 | 122,371,274 |
| Response p99 | 182,467 | 127,366,810 |
| Release lateness p50 | 58,062 | 57,742 |
| Work start minus actual release p50 | 28,673 | 63,766,498 |
| Deadline misses | 0/1,000 | 1,000/1,000 |

The high-condition sequence-0 response in its five repetitions ranged from 1.768480 ms to 2.155493 ms; sequence-199 response ranged from 127.366810 ms to 129.613625 ms. `work_start_ns - actual_release_ns` is a combined pre-work delay, not a directly sampled queue-depth or queue-wait metric.

## Explanatory hypothesis, not root cause

For a deterministic single-server FIFO approximation with period `T=1,000,000 ns` and constant service interval `C=1,622,102 ns`, `R(n) = C + (n-1)*max(0,C-T)` predicts `R(200)=125,420,400 ns`. The observed five sequence-199 responses are about 1.95–4.19 ms higher. This is consistent with backlog accumulation when the representative wall interval exceeds the arrival interval, but it is not an independent causal intervention: `C` is a pooled observed wall interval, not thread CPU time or a constant per-job service time; OS scheduling, clock uncertainty, thermal conditions, and the fixed order of the original conditions remain limitations.

The reviewer proposes comparing response against sequence and a fixed model, recording actual queue depth/high-water mark, separating thread CPU from wall work intervals, and testing several worker counts and workload levels. The new runtime instrumentation is being developed separately; do not treat these proposed tests as already executed or infer that scheduling alone can eliminate overload.

## E/E and CI review context

- At PR #6 head `0d66168`, greedy routing called an all-simple-path generator and retained its first shortest-hop path. Bounded lazy enumeration and a bounded BFS candidate are now under development in the working tree; no measured BFS speedup is established. The CPU-versus-traffic example is a synthetic fixture, not a vehicle architecture result.
- Current mapping objective is CPU, RAM, link, then aggregate traffic lexicographic ordering. Proposed nominal/robust or weighted objectives are separate comparisons and are not owner-frozen. Existing eight-function fixtures fix each function's allowed node and do not test placement quality.
- The reviewer flagged PR #4 zero-test/skip behavior, PR #5 steady-clock versus `CLOCK_MONOTONIC` comparison, queue-depth-dependent selection overhead, and configure-time provenance drift for targeted follow-up. These observations are review leads, not confirmed defects or merge approval.
