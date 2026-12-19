# R-07 AGX CPU/GPU contention exploratory pilot

## Correction status

The original acceptance gate is `INVALID`: it treated host submit-to-slot-sync lifetime as device execution overlap, allowed vacuous conservation checks, omitted achieved GPU release cadence, and compared unaligned external telemetry. [Correction revision 1](corrections/rev-001/README.md) preserves the original manifest hash and every raw artifact hash. No workload was rerun and the original derived `analysis.json` files remain preserved as superseded evidence.

The retained raw data remains useful as one fixed-order exploratory pilot. Strict reanalysis validates exact CPU identities and terminal status vocabulary plus exact GPU identities, completion status, and emitted configuration. It does not establish concurrent device execution, causality, significance, ranking, or a reason to implement adaptation.

## CPU outcomes

All units below are ns except throughput. Every CPU distribution has 90 samples. Exact identities are `A/B/C x 0..29`; recognized terminal statuses are non-vacuously conserved.

| Condition | Terminals / offered | Misses | Response p50 / p95 / p99 | Release jitter p50 / p95 / p99 | Queue p50 / p95 / p99 | Blocking p50 / p95 / p99 | Throughput jobs/s |
|---|---:|---:|---:|---:|---:|---:|---:|
| CPU-only | 90 / 90 | 0 | 2,371,481 / 3,034,234 / 3,109,659 | 68,276 / 84,475 / 87,061 | 850,955 / 2,332,222 / 2,396,766 | 1,696 / 4,448 / 7,168 | 307.230 |
| Host-control | 90 / 90 | 0 | 2,405,999 / 3,116,445 / 3,226,148 | 69,137 / 81,972 / 90,142 | 871,499 / 2,407,582 / 2,516,608 | 2,081 / 11,424 / 24,800 | 307.200 |
| GPU-compute | 90 / 90 | 0 | 2,382,577 / 3,057,247 / 3,127,068 | 70,391 / 84,317 / 93,625 | 858,859 / 2,345,374 / 2,399,839 | 1,696 / 6,592 / 10,368 | 307.004 |
| GPU-memory | 90 / 90 | 1 | 2,003,608 / 3,035,937 / 4,416,617 | 62,611 / 71,901 / 76,511 | 848,107 / 2,332,286 / 3,642,542 | 1,537 / 7,424 / 9,248 | 308.632 |

The sole observed miss was task C sequence 26 in GPU-memory. One fixed-order observation cannot attribute the miss to GPU memory.

## GPU host release and timing

Each paired condition has exact sequences `0..159`, `COMPLETE` status, and the declared period/in-flight/bytes/access/work configuration. “Target rate” is configured, while “achieved rate” is calculated from first-to-last host `release_ns`. Overrun counts releases whose `release_ns - scheduled_ns` exceeds one 2.5 ms period.

| Condition | Target / achieved Hz | Release lateness p50 / p95 / p99 / max | Lateness sum | Overruns | Host submit p50 / p95 / p99 | Host sync p50 / p95 / p99 | CUDA kernel event p50 / p95 / p99 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Host-control | 400 / 400.018 | 64,786 / 79,676 / 115,952 / 369,145 | 10,982,833 | 0 | 15,264 / 42,976 / 48,289 | 2,176 / 6,048 / 7,040 | N/A |
| GPU-compute | 400 / 400.014 | 61,969 / 72,884 / 74,072 / 86,836 | 10,140,851 | 0 | 28,224 / 64,513 / 82,977 | 1,952 / 4,608 / 6,304 | 291,680 / 310,752 / 327,200 |
| GPU-memory | 400 / 298.740 | 76,794,917 / 128,967,252 / 133,324,843 / 134,838,302 | 12,253,454,610 | 158 | 18,816 / 35,808 / 44,705 | 3,188,040 / 3,390,892 / 7,522,495 | 6,430,464 / 6,655,296 / 14,796,640 |

Host CPU work intervals intersect 53, 53, and 70 submit-to-slot-sync lifetimes for host-control, GPU-compute, and GPU-memory. These are host bookkeeping intersections only. CUDA events report device durations but no absolute host-aligned device start/end timestamps, so device execution overlap is `UNPROVEN`.

## External telemetry

The preserved `tegrastats` logs contain 5, 11, 10, and 12 samples for CPU-only, host-control, GPU-compute, and GPU-memory. They lack monotonic per-sample timestamps and exact workload-window alignment, and include unmatched collector tails. They are not condition-comparable. EMC utilization and GPU/EMC frequency are absent from this output format and remain unavailable.

## Integrity and limitations

`corrections/rev-001/raw-sha256.json` verifies the immutable config, CPU/GPU CSV, process logs, and telemetry logs. The original derived analysis is retained rather than silently replaced. This is synthetic, one-run, fixed-order exploratory evidence with unknown cross-clock uncertainty, no aligned device execution intervals, no aligned telemetry comparison, no TensorRT inference, and no causal or adaptive-controller conclusion.
