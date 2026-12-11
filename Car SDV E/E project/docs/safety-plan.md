# Functional safety-inspired development plan

Reference ISO 26262 concepts (system/software development and traceability); this academic bench is not an automotive safety certification or ASIL claim.

## Item definition draft
Synthetic vehicle state and control requests, central compute, zone gateway, local ECU, isolated bus and simulated plant. External vehicle systems and production actuators are out of scope.
Define operating modes, interfaces, failure assumptions and boundaries before analysis. HARA severity/exposure/controllability ratings require a defensible item context; do not invent automotive ASIL values for a bench.

## Safety mechanism concept
NORMAL → DEGRADED/local fallback → SAFE STATE as applicable; RECOVERY only after validity, health and freshness checks. For bench output, safe state is predefined by simulated plant specification, not universally zero in a real vehicle. Local control authority and command expiry defined before enabling any output. Watchdog, sequence, data freshness, plausibility and heartbeat are candidates; avoid claiming redundancy without independence analysis.

## Initial fault cases
| Fault | Candidate response | Evidence |
|---|---|---|
| central service stopped | local heartbeat timeout and fallback | T08 trace |
| isolated link interrupted | freshness/timeout, no stale commands | T08 |
| missing/invalid synthetic sensor data | reject/flag invalid | T04 |
| resource overload | deadline monitor, bounded queue | T07 |
| local ECU task stopped | bench watchdog safe output | T08 |
| service recovery | version/health/freshness validation | T09 |

## Required artifacts
Item definition, assumptions, draft hazard analysis, safety goals, functional/technical safety requirements, FMEA, FTA, traceability matrix and verification report. Start with a small synthetic function and maintain IDs linking hazard → goal → requirement → mechanism → test → evidence. Document residual risks and untested scenarios. No actual vehicle network or actuator access.
