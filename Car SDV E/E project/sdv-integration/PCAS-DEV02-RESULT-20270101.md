# PCAS DEV02 developmental result

This is a bounded post-hoc description of a synthetic developmental study, not
an independently prereviewed holdout, a full V8 strict validation, or evidence
of a speedup, feasibility, WCET, or real-ECU behavior. Raw data and the local
analysis remain private; this summary contains no raw logs or private paths.

## Scope and provenance

The frozen four-arm plan completed 64 serial runs, four scenarios by four
blocks by four arms, with 240 jobs per run. All 64 invocations succeeded and
the frozen analyzer marked 64 valid runs and 16 complete blocks. An independent
post-hoc analysis checked recorded raw hashes and job/selected-event
conservation; a separate raw-output audit reproduced the principal counts and
pooled percentiles. These are local consistency checks, not independent custody.

At study freeze, the local source mapping recorded 121 files in both the runtime
tree and the captured source inventory, with no added, missing, or changed
files. The local study binding recorded executable SHA-256
`3701d9655de8103a148d054e6dae1c4cb43fc63376689e96c24e718df2723f58` and
the plan names that executable. The executable's build metadata does not record
a source commit, dirty state, or capture time. This local mapping and binary
binding are not an independent build attestation; a later CI build is not the
study binary.

## Pooled descriptive outcomes

Each arm offered 3,840 jobs across four different scenarios. Event-level
percentiles use the nearest-rank inverted empirical CDF; events within runs are
dependent. Terminal latency includes expired jobs and is not their delivery
latency. Decision duration covers SELECTED and WAIT events in the reported
locked dispatch interval, excluding NO_READY_IDLE. Goodput is on-time and VALID
jobs divided by the sum of active wall windows, not process wall time or
host-wide throughput.

| Arm | Terminal latency ms p50/p95/p99 | Decision us p50/p95/p99 | On time | LATE | Expired | Completion after deadline | Goodput/s |
|---|---|---|---:|---:|---:|---:|---:|
| EDF | 1.745 / 4.445 / 4.775 | 0.256 / 0.960 / 1.216 | 3658 | 88 | 94 | 160 | 293.78 |
| Fixed guard | 1.749 / 4.263 / 4.788 | 1.504 / 7.200 / 12.384 | 3677 | 75 | 88 | 159 | 295.26 |
| Baseline PCAS | 1.748 / 4.448 / 4.700 | 1.408 / 7.104 / 12.096 | 3665 | 75 | 100 | 143 | 294.35 |
| Optimized PCAS | 1.753 / 4.462 / 4.681 | 1.504 / 7.712 / 12.160 | 3642 | 94 | 104 | 168 | 292.49 |

Decision samples were 4,165 for fixed guard and 3,840 for each other arm.
Completion-after-deadline is a separate timestamp comparison, includes expired
rows, and overlaps terminal categories; it must not be added to LATE or expired.
All expired rows were STALE. The broader non-on-time totals were 182, 163, 175,
and 198 respectively.

## Activation and limitations

All 16 optimized runs latched acceleration to the reference path; cache hits
were zero and misses were 67. There were 16 static builds and 37 static
queries, 16 incremental builds and 67 incremental queries, 3,773 reference
queries and 16 latch transitions. The 2,399 overrun and 14 jitter reason counts
are observed totals, not ordered first causes. Configuration is not activation:
these runs do not demonstrate sustained full acceleration.

No deliberate unexpected-arrival or overrun stimuli were injected. Power,
energy, thermal/frequency stability, exclusive host custody, static setup cost,
separate cache allocation, WCET, and physical ECU behavior were not established.
Four runs per scenario and arm, pooled dependent events and the fixed study
ordering do not support causal or population-tail claims.
