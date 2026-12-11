# Functional safety-inspired development plan

Reference ISO 26262 concepts (system/software development and traceability); this academic bench is not an automotive safety certification or ASIL claim.

## Item definition draft
Synthetic vehicle state and control requests, central compute, zone gateway, local ECU, isolated bus and simulated plant. External vehicle systems and production actuators are out of scope.
Define operating modes, interfaces, failure assumptions and boundaries before analysis. HARA severity/exposure/controllability ratings require a defensible item context; do not invent automotive ASIL values for a bench.

## Safety mechanism concept
NORMAL → DEGRADED/local fallback → SAFE STATE as applicable; RECOVERY only after validity, health and freshness checks. For bench output, safe state is predefined by simulated plant specification, not universally zero in a real vehicle. Local control authority and command expiry defined before enabling any output. Watchdog, sequence, data freshness, plausibility and heartbeat are candidates; avoid claiming redundancy without independence analysis.

## Owner-approved synthetic timing targets (2026-12-12)

Use one `CLOCK_MONOTONIC` domain and nanosecond timestamps for this single-host bench. Let `t0` be the receive time of the last valid central heartbeat, `td` the fault-detection time, and `ts` the time the synthetic safe state is established. The initial targets are:

- Detection: `td - t0 <= 30 ms`.
- Post-detection fallback transition: `ts - td <= 20 ms`.
- End-to-end fallback: `ts - t0 <= 50 ms`.

The 20 ms transition budget is the remainder after the 30 ms detection budget. T08 records all three timestamps, results and measured clock uncertainty. This is an experimental bench target, not an OEM requirement, hard real-time guarantee, ISO 26262 claim or ASIL claim. If measured uncertainty overlaps a threshold, report the result as inconclusive against that threshold rather than asserting a pass.

## Initial fault cases
| Fault | Candidate response | Evidence |
|---|---|---|
| central service stopped | local heartbeat timeout and fallback | T08 trace with t0, td, ts and all three timing checks |
| isolated link interrupted | freshness/timeout, no stale commands | T08 |
| missing/invalid synthetic sensor data | reject/flag invalid | T04 |
| resource overload | deadline monitor, bounded queue; account dropped, expired and unfinished jobs separately | T07 |
| local ECU task stopped | bench watchdog safe output | T08 |
| service recovery | version/health/freshness validation | T09 |

## Required artifacts
Item definition, assumptions, draft hazard analysis, safety goals, functional/technical safety requirements, FMEA, FTA, traceability matrix and verification report. Start with a small synthetic function and maintain IDs linking hazard → goal → requirement → mechanism → test → evidence. Document residual risks and untested scenarios. No actual vehicle network or actuator access.
