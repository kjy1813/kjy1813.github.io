# Validation & benchmark protocol

## Test matrix
| ID | Scope | Test | Acceptance / evidence |
|---|---|---|---|
| T01 | Common | same scenario through each topology | equivalent expected outputs, workload identity |
| T02 | EE | capacity, affinity, separation, infeasible mapping | independent validator and negative tests |
| T03 | Common/SW | signal/service round trip, schema version | correct units, IDs, sequence and payload |
| T04 | Common/SW | invalid/stale/missing signal | controlled rejection, no stale output |
| T05 | EE | mapping/topology traffic and latency | model vs measurement, solver gap, trace |
| T06 | SW | service lifecycle/restart | deterministic startup and recovery state |
| T07 | SW | workload sweeps, baseline vs proposed | p50/p95/p99/max observed, jitter, miss, throughput |
| T08 | Safety | central service/link interruption on own bench | detection and fallback times, expected simulated output |
| T09 | Safety | recovery and repeated fault | no stale state use; verified recovery criteria |
| T10 | Both | reproduce experiment from run manifest | matching config, evidence, test report |

## Fair comparisons
Synthetic logical ECU counts 8/16/32/64; offered network load nominal 10/30/50/70/90/95% where feasible; AI off/on; fixed seed and payload distribution. Label achieved rather than only requested load, and explain bottlenecks. Start with a smaller matrix, expand after stability. Use randomized/alternating order, fixed warmup and measurement interval, at least 5 repeats per key condition as initial plan. Report individual runs and dispersion/confidence intervals as appropriate. Keep power mode, thermal conditions, CPU affinity, compiler/build flags, OS and middleware version fixed unless the variable is part of the experiment.

Deadline miss rate = (late + dropped + unfinished after defined drain policy)/released tasks; avoid double-counting. P99 for completed messages is conditional and must be reported alongside loss. Compare arrival and completion timestamps; jitter definition must be fixed (e.g. deviation from nominal inter-completion period). One-way latency requires verified clock uncertainty; otherwise RTT or local segment only. Max observed is not WCET.

## Run record
run_id, track, test_id, UTC/KST timestamp, commit_sha, hardware, OS/kernel/toolchain, config path/hash, seed, warmup/duration, clock error, temperature/power mode, offered/achieved load, sample count, raw path, analysis version, result, limitations.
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
