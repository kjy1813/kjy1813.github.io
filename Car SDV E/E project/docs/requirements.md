# System requirements v0.1 (draft)

All numbers provisional bench targets; freeze after M0 baseline feasibility review. No actual vehicle safety requirements or ASIL classification asserted.

| ID | Requirement | Verification |
|---|---|---|
| SYS-01 | All topology modes expose equivalent functional workload and signal semantics | T01 |
| SYS-02 | Configured node/link capacity and affinity constraints enforced | T02 |
| SYS-03 | Every valid sample carries source, sequence, unit, validity and timestamp | T03 |
| SYS-04 | Invalid, stale, unsupported version inputs rejected or marked invalid | T04 |
| EE-01 | Mapping assigns each function exactly once and rejects infeasible models | T02 |
| EE-02 | Report modeled and measured network/compute performance separately | T05 |
| SW-01 | Services register, start, stop and restart with versioned contract | T03/T06 |
| SW-02 | Under defined workload, report all timing misses including drops and unfinished tasks | T07 |
| SW-03 | Proposed runtime targets lower critical P99 latency and misses than FIFO without hiding throughput trade-off | T07 |
| SAF-01 | Synthetic local controller detects lost valid central heartbeat and enters defined fallback within initial target 50 ms from last valid heartbeat | T08 |
| SAF-02 | Recovery requires fresh valid state and explicitly verified transition; stale commands never applied | T09 |
| VAL-01 | All runs carry code SHA, environment, config, seed, raw evidence and test outcome | T10 |
| VAL-02 | Unit, SIL and physical bench evidence explicitly distinguished | T10 |

## Non-functional and acceptance notes
Initial P99 critical latency improvement target 30%; high-load miss rate relative reduction 80% if baseline nonzero; gateway P99 processing <=1 ms; jitter reduction 50%; synthetic telemetry volume reduction 20%; detection <=30 ms from last valid heartbeat. These are goals, not evidence, and must be reconciled with actual configured heartbeat period and safe-state budget.
Define relative vs percentage-point change, denominator, failure behavior and workload before measurement. No claim of certified functional safety, production-ready vehicle integration or measured worst-case execution time.
