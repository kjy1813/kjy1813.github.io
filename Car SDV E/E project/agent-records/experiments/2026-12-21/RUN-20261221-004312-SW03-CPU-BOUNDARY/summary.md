# RUN-20261221-004312-SW03-CPU-BOUNDARY

Status: **BLOCKED at the preregistered calibration feasibility gate**. No study process or policy outcome was launched.

The source-current Release binary was rebuilt from commit `3883d0079f64877f0f30df7282a9e219bdd56843`. Its SHA-256 is `e10eb8927519032d3aa09b09ecea6475fa811e55b6809669a7bff2880ff5a958`; all 74 tracked runtime/common-platform source files verify against `source-sha256.txt`, with aggregate `49dc8d6e...60aedc`. The repository was dirty from retained experiment records, while the tracked runtime/common-platform trees had no diff from HEAD. Serial CTest passed 26/26 before preregistration.

The frozen design contained 320 serial study processes: five user-space dispatch configurations, five repetitions, six boundary offsets, a 5 ms nonboundary control, trace-off pairs, two valid fixed-guard values, and p50 versus p95 configured-cost levels. The order hash is `3602c0d8...f06ca`; preregistration hash is `f41e7abe...88aea`. No GPU, profiler, system setting change, or concurrent runtime was observed.

## Calibration and stop

All 15 calibration processes passed and retained 180/180 unique, on-time terminal jobs. All config/result/decision hashes verify. Fresh floor-index handler-wall observations were:

| Task | Iterations | min ns | p50 ns | p95 ns | max ns |
|---|---:|---:|---:|---:|---:|
| A | 176,000 | 590,184 | 918,316 | 1,213,201 | 1,231,024 |
| B | 416,000 | 1,391,186 | 2,009,851 | 2,589,123 | 2,852,166 |
| C | 264,000 | 883,531 | 1,376,242 | 1,811,064 | 1,850,073 |

The preregistered gate required every main p95 estimate plus the 274,000 ns guard to be strictly below its task deadline before any study launch. For C, `1,811,064 + 274,000 = 2,085,064 ns`, exceeding the 2,000,000 ns deadline by **85,064 ns**. The selector exited nonzero and the campaign stopped. P50 would be arithmetically feasible, but changing the main estimate or continuing only favorable arms would violate the frozen rule, so no study job was started.

Actual-versus-configured study cost is therefore unavailable. The retained p50/p95 values are observations used as proposed heuristic configuration inputs, not independent predictions, application costs, WCET, or hard-real-time evidence.

## Telemetry and safety

The fresh 17-column decision schema is present. Calibration retained 180 selected events and **195 `NO_READY_IDLE` events totaling 739,052,825 ns**, separately from zero deliberate policy `WAIT` events. Trace loss, dispatch loss, no-ready loss, and both clock-unavailable counts were zero. The calibration used ordinary EDF, so zero policy waits is expected only for this calibration and says nothing about the unrun release-aware study.

Thirty pre/post safety samples recorded maximum 48.906 C and minimum 60,107,997,184 available bytes. Some unreadable thermal-zone files emitted warnings, but every retained sample used the maximum among numeric available zones. No runtime, GPU contention, Nsight, NCU, or perf process remained at closure.

The first selector invocation failed before reading outcomes because its glob counted stdout/stderr files; the retained narrow pre-policy fix filters directories and leaves every frozen statistic and threshold unchanged. A malformed read-only DuckDB shell query also failed before a corrected aggregation query. Both failures are disclosed; no calibration bundle was rerun or excluded.

This run precisely names a blocker rather than supplying the requested comparison. It supports no policy ranking, offset boundary, guard/cost effect, trace effect, schedulability, causality, feasibility, WCET, or hard-real-time claim.
