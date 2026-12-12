# System requirements v0.3 (owner-approved bench directions; no production vehicle claim)

Initial workload periods and the safety timing split are owner-approved isolated-bench targets. Performance improvement targets and AI-proposed signal fixture ranges remain provisional, not measurements. No actual vehicle requirement or ASIL classification is asserted.

| ID | Requirement | Verification |
|---|---|---|
| SYS-01 | All topology modes expose equivalent functional workload and signal semantics | T01 |
| SYS-02 | Configured node/link capacity and affinity constraints enforced | T02 |
| SYS-03 | Every sample uses the versioned Signal Catalogue with explicit data type, SI unit, range, coordinate frame where applicable, source, sequence, validity and `CLOCK_MONOTONIC` timestamp in ns | T03 |
| SYS-04 | Invalid, stale, unsupported-version, out-of-range, duplicate-sequence and incomparable-clock inputs are rejected or explicitly classified | T04 |
| SYS-05 | Periodic tasks use absolute releases `origin + phase_offset + k × period`; initial configuration uses D=T and supports 0<D<T and per-task phase offsets; require 0<D≤T | T01/T07 |
| SYS-06 | Deadline, signal/result freshness and request TTL are separate fields and checks; job identity is run-scoped | T01/T04/T07/T10 |
| SYS-07 | Each run records config/catalogue hashes, partition, RNG algorithm/version and uint64 seed | T01/T10 |
| EE-01 | Mapping assigns each function exactly once and rejects infeasible models | T02 |
| EE-02 | Report modeled and measured network/compute performance separately | T05 |
| SW-01 | Services register, start, stop and restart with versioned contract | T03/T06 |
| SW-02 | Under a bounded queue, account each released job exactly once as on-time, late, dropped, expired or unfinished-after-drain; retain a reason for dropped/expired/unfinished | T07 |
| SW-03 | Proposed runtime targets lower critical P99 latency and service deadline-miss rate than FIFO without hiding throughput trade-off | T07 |
| SW-04 | Initial AI admission candidate is newest-valid-first for queued, not-yet-dispatched work; apply identical semantics to comparators and report AI Goodput and result freshness | T07/T08 |
| SW-05 | Count each released job at most once as a deadline miss when no valid result is delivered by its absolute deadline; report independently from the mutually exclusive terminal-status counts | T07 |
| SAF-01 | Synthetic local controller detects loss of valid central heartbeat within 30 ms from last valid heartbeat | T08 |
| SAF-02 | Recovery requires fresh valid state and explicitly verified transition; stale commands never applied | T09 |
| SAF-03 | Synthetic fallback transition completes within 20 ms after detection | T08 |
| SAF-04 | Total time from last valid heartbeat to synthetic safe state is within 50 ms (30 ms detection + 20 ms transition budget) | T08 |
| VAL-01 | All runs carry code SHA, environment, config, seed, raw evidence and test outcome | T10 |
| VAL-02 | Unit, SIL and physical bench evidence explicitly distinguished | T10 |
| VAL-03 | Scenario replay records RNG algorithm/version, seed, Calibration/Training/Validation/Holdout partition, catalogue hash and config hash | T01/T10 |

## Non-functional and acceptance notes
Initial P99 critical latency improvement target 30%; high-load service deadline-miss-rate relative reduction 80% if baseline nonzero; gateway P99 processing <=1 ms; jitter reduction 50%; synthetic telemetry volume reduction 20%. These remain performance ambitions, not evidence. The miss rate is `deadline_miss_count / released_count`, where the numerator counts unique jobs with no valid result delivered by deadline; terminal-outcome counts are separate and are not added to it. Safety timing is specified in SAF-01/03/04 and applies only to the isolated synthetic bench. Use CLOCK_MONOTONIC timestamps and report measured uncertainty; these are experimental targets, not proven worst-case bounds.
Define relative vs percentage-point change, denominator, failure behavior and workload before measurement. Timing targets are not proven worst-case bounds. No claim of certified functional safety, production-ready vehicle integration or measured WCET.
