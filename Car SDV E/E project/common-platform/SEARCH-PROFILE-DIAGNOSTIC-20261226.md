# Search profile diagnostic, 2026-12-26

This report summarizes separate profile-on replays after the cycle-1 policy and
candidate artifacts were frozen. It is not telemetry from the primary
artifact-producing invocations and did not affect their selection. The fixture
is synthetic, with eight functions and finite endpoint-route candidates.

Five train cases were replayed for each method. Every replay returned
`candidate_found`. Local, balanced, and adaptive respectively performed 24,
33, and 42 candidate evaluations per case; each recorded zero accepted moves,
swaps, or three-function moves. All 25 recorded starts had identical initial
and final objectives. Balanced and adaptive selected the same candidate in the
earlier exposed-source diagnostic; in this replay all ten local/balanced
candidate and objective outputs matched their respective primary artifacts.
There was no primary adaptive arm, so adaptive replay counts cannot be
attributed to a primary adaptive invocation.

The following are profile-on elapsed medians in milliseconds, with five cases
per method:

| Method | Initialization | Improvement | Move | Swap | Redistribution |
|---|---:|---:|---:|---:|---:|
| local | 1.558639 | 0.729031 | 0.724615 | 0.001856 | N/A |
| balanced | 1.677584 | 1.452590 | 1.447534 | 0.002720 | N/A |
| adaptive | 1.800625 | 2.191061 | 2.184405 | 0.003808 | 0.829352 |

Adaptive used one reinitialization and nine additional candidate evaluations
per case versus balanced, without changing the observed source candidate or
objective in this fixture. That is a bounded diagnostic explanation of work
allocation, not proof of why the earlier diagnostic-only holdout worsened.
In the separately preregistered fresh holdout, balanced did not meet its
improvement threshold and the frozen rule selected local fallback; see
`FINAL-HOLDOUT-20261226-RESULT.md`.

Timing scopes are inclusive and nested: move and swap lie inside improvement,
and validator/objective work lies inside candidate evaluation. Do not sum the
columns. Profile clock reads perturb execution and may affect wall-limit
termination. The per-start and top-level timers also have different boundaries.
These five observations do not establish timing superiority or generalization.
The raw records and additive audit corrections remain privately retained; the
native dependency closure and authenticated chronology are not established.
