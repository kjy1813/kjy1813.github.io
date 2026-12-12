# Validation & benchmark protocol

## Test matrix
| ID | Scope | Test | Acceptance / evidence |
|---|---|---|---|
| T01 | Common | same versioned scenario through each topology; absolute release/phase-offset replay | equivalent expected outputs, offered-job identities and config/catalogue hashes |
| T02 | EE | capacity, affinity, separation, infeasible mapping | independent validator and negative tests |
| T03 | Common/SW | signal/service round trip and Signal Catalogue version | type, SI unit, range, coordinate frame, ID, sequence, source and timestamp preserved |
| T04 | Common/SW | invalid/out-of-range/stale/missing/version/sequence/clock-domain/uncertainty signal cases | distinct validation/freshness reasons (`MISSING_INPUT` for missing samples); freshness_checks.csv has source/check domains, offset, source/check timestamps, uncertainty and age; incomparable/unknown clocks are UNKNOWN, never fresh |
| T05 | EE | mapping/topology traffic and latency | model vs measurement, solver gap, trace |
| T06 | SW | service lifecycle/restart | deterministic startup and recovery state |
| T07 | SW | workload sweeps, bounded queues, baseline vs proposed | p50/p95/p99/max observed, jitter, on-time/late/dropped/expired/unfinished accounting, AI Goodput and result freshness |
| T08 | Safety | central service/link interruption on own isolated bench | record t0/td/ts; check detection <=30 ms, transition <=20 ms, total fallback <=50 ms; expected synthetic output |
| T09 | Safety | recovery and repeated fault | no stale state use; verified recovery criteria |
| T10 | Both | reproduce experiment from run manifest | matching config, evidence, test report |

## Fair comparisons
Initial scenario families are Steady, Perception Burst and Logging Burst; Parking-like, Service Failure and Idle are later extensions. Use separate Calibration, Training, Validation and Holdout partitions; record `std::mt19937_64` algorithm/version and explicit uint64 seed per run. Payload and virtual ECU capacities are explicit synthetic variables; execution costs are calibrated on AGX. Offered network/load matrices remain experimental and must be hashed/frozen per comparison. Label achieved rather than only requested load, explain bottlenecks, use randomized/alternating order, fixed warmup/measurement intervals and at least five repeats per key condition as an initial plan. Report individual runs and dispersion/confidence intervals as appropriate. Keep power mode, thermal conditions, CPU affinity, compiler/build flags, OS and middleware version fixed unless the variable is part of the experiment.

Each released job has exactly one terminal outcome: on-time, late, dropped, expired or unfinished-after-drain; these five counts sum to released jobs. Independently, a job is a service deadline miss iff no valid result was delivered with `result_delivery_ns <= deadline_ns`. Compute `deadline_miss_count` over unique release IDs and `deadline_miss_rate = deadline_miss_count / released_count` (undefined when no jobs were released). A dropped/expired/unfinished job is one terminal outcome and one deadline miss, never several terminal outcomes; never add terminal counts to the miss count. `work_completion_ns` records processing completion and may exist for dropped/expired work; it does not substitute for result delivery. Freshness (input/result source-event age at its check), TTL (request validity from release) and deadline (valid result delivery bound) are distinct dimensions. P99 for work completion and valid result delivery is conditional and must be reported with terminal counts, deadline misses and AI Goodput/freshness. Compare absolute release, work-completion, result-delivery and terminal timestamps using CLOCK_MONOTONIC ns on the AGX and report instrumentation overhead/uncertainty. Jitter definition must be fixed (e.g. deviation from nominal inter-completion period). One-way cross-host latency requires separately verified clock uncertainty; otherwise use RTT or local segments only. Max observed is not WCET.

## Run record
run_id, track, test_id, UTC/KST timestamp, source_commit, hardware, OS/kernel/toolchain, config/catalogue hashes, partition, RNG algorithm/version, seed, warmup/duration/drain duration and policy, CLOCK_MONOTONIC source/domain/resolution/uncertainty, freshness_uncertainty_limit_ns, suspend/reboot/domain-change observed state and handling, timestamp instrumentation mode/overhead, temperature/power mode, offered/achieved load, released/completed-on-time/late/dropped/expired/unfinished counts, deadline_miss_count/rate, work-completion/result-delivery latency summaries, sample count, artifacts (paths/checksums), analysis_version, result_summary, limitations.
Store CSV/JSON raw logs and analysis script; plots cite run IDs. No cherry-picking; retain failed tests and anomalous runs with explanation.

## Evidence levels
Host unit test != SIL integration != physical CAN/MCU bench != HIL with simulated plant != real vehicle validation. Use exact level in report. P1 architecture and P2 runtime experiments share input workload but separate research claims.

## Performance evidence extension
See [performance plan](performance-plan.md) for primary KPI selection, matched comparisons, improvement formula and claim review. Track the original offered workload, output quality and task coverage to rule out false wins. Report per-class and overall results, effect sizes and repeat variability. Freeze primary scenarios and guardrails before optimizing; preserve original baselines, even if an improvement fails. For manual vs automated validation, compare equivalent test coverage and human active time separately from elapsed time. Log regression failures in ../troubleshooting/.

## Hardware evidence stage labels (ADR-0002)
Stage 1 (required): AGX Orin host-only virtual ECU/vcan + local service measurement. Label P1 topology and cross-node estimates MODELED or EMULATED; label P2 scheduling/queueing measured ON AGX when actually executed. Stage 2 (optional): MCU/physical CAN measurements; Stage 3 (optional): AGX–Nano physical Ethernet and distributed fault studies; Stage 4 (optional): PC. Do not call Stage 1 HIL, and do not infer independent ECU fault domains from AGX processes. Cross-device measurements require verified clock-sync uncertainty, and benchmark improvements must use per-platform baseline/proposed pairs.

## v0.2 expanded tests
R-01 deterministic scenario replay, R-02 accounting and instrumentation overhead, R-03 tiny exhaustive mapping oracle and independent validator, R-04/R-05 held-out scenarios, equal-budget objectives and solver status, R-06 absolute release timing and deadline accounting, R-07 controlled resource interference, R-08 freshness/admission/overload/fixed-rate comparison, R-09 negative and recovery regression, R-10 cross-track factorial. Detailed protocol in experiment-matrix.md. Preserve all scenarios, runs and negative results.

## Execution evidence location
Use [agent-records/experiments](../agent-records/experiments/README.md) for the canonical published run manifest and compact sanitized evidence, with analysis in agent-records/results/. Existing proposed benchmarks/ code/raw working directories may hold working data; avoid duplicate canonical records. Each report links the exact code commit/config and run IDs, includes invalid/failed runs and explains any external raw-data storage or unavailable evidence. No secrets or large raw binaries in Pages repository.
