# EE cycle 3 direct-CLI development commitment

This record fixes the scientific inputs and decision before model generation
or policy evaluation. The prior cycle-3 command sheets were rejected before
policy launch and remain preserved; their execution procedures are superseded
by a direct invocation of the existing comparator and receipt APIs. No new
general-purpose runner or optimizer is introduced.

- Frozen scientific packet SHA-256: `59364747e901e853e7d32769cdf8230e2306b293c6d04bc01147af08ddef6cbb`
- Frozen planned-cell table SHA-256: `82fcd0efaaf142d93fc642d1c47c842c2ae461e052bdb9b6d4924a0c026df866`
- Frozen model-input table SHA-256: `427b98c48df624deda27de0de78e44da68effb9fcd6d92f3960742fae626ea9e`
- Exact source commit: `5633549f9dabc97129610efbd42832fac3011e6c`
- Qualified provider SHA-256: `c8d953f4f248c15a0986784d73c2fea0faec4f3f12bf9e46d2178fd21ca486ee`

Five fixed synthetic validation inputs are evaluated in the frozen paired
order. Local and `four` use the same model, objective, candidate cap
1,000,000, iteration cap 1,000 and 30,000 ms target. Local disables four-way
reassignment; `four` uses a 10,000-combination allowance and full objective
evaluation. Common caps do not imply equal work. Feasible incumbents stopped
by a search limit are admissible only if all validation, receipt, identity and
deadline checks pass; missing or invalid incumbents are not infeasibility proof.

Before policy calls, generate each fixed model once, verify the complete
source configuration and revision, and externally record the resulting model
registry. For each planned arm, retain the exact supported CLI argument vector,
stdout, stderr, return status, timing and original artifact/receipt. Admit an
arm only after the existing receipt and artifact APIs verify the same consumed
bytes, expected method, comparison digest, model/config identities, limits,
feasibility and deadline. Retain failed and unattempted rows without rerun.

Select `four` only if all ten arms are admitted and the exact median paired
objective reduction is at least 1%. Otherwise select Local only if all five
Local arms are admitted; otherwise the study is inconclusive. A zero Local
objective makes relative promotion undefined. Timing cannot select the winner.
Freeze the single selected policy and its five artifact hashes before any
separate profile replay or new holdout is considered.

The owner approved trusting the executing UID/operator for this direct study.
Receipt authenticity and protection from malicious same-UID replacement are
not established. Native dependency closure is partial. This is development
evidence for a synthetic finite candidate space, not a production or global
optimality claim. No policy or holdout was run before this commitment.
