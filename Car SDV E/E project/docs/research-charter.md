# Research charter — conditional centralization

Status: v0.2 PROPOSED technical direction; AGX-first and performance/troubleshooting objectives are owner decisions. Project owner: user. AI suggestions are not owner-authored opinions.

## Thesis and scope
Vehicle centralization can simplify software integration but may increase shared-resource contention and failure impact. The research question is **when** centralization is beneficial and **which functions/time budgets** should remain isolated. Do not assume Zonal wins all cases. P1 studies spatial allocation; P2 studies temporal execution; shared testbed is not two separate achievements.

| Question | Proposed hypothesis | Disproof |
|---|---|---|
| RQ1 | Nominal/mean-load placement can be fragile under changing correlated demands; robust fixed placement can improve held-out headroom with bounded traffic penalty | nominal already robust, robust solution costs more without meaningful gain, or same-objective solver beats heuristic |
| RQ2 | GPU/shared-resource interference can impair critical service timing even with CPU separation; adaptive admission improves latency/goodput trade-off over tuned static rates | no measurable interference, CPU affinity alone suffices, or adaptive policy is dominated by fixed-rate baseline |
| RQ3 (optional) | Spatial placement and temporal control interact; best combination depends on scenario and resource budget | additive/no interaction or degraded combination |

## What is personal differentiation?
Measured problem selection, own model/algorithm/implementation, alternatives and trade-offs, independent validation, honest boundary conditions and decision rules. A renamed standard algorithm or integration of open-source components alone is not a novelty claim. Prior art explicitly includes ECU allocation, mixed-criticality scheduling, resource isolation. Specific contribution is an experimental design and proposed combination on a reproducible AGX testbed; scientific novelty must be separately established.

## Owner decision journal (append-only)
Confirmed by owner: target Hyundai/Mobis bachelor-level SDV and E/E roles; two distinct tracks on shared AGX Orin; optional hardware expansion; meaningful measured improvements; retain successes and troubleshooting.
Not yet decided: numeric synthetic fixture ranges, per-run seeds, payload/capacity/workload values, burst parameters, per-class freshness/TTL and queue limits, acceptable timing uncertainty, minimum useful AI Goodput, algorithm parameters and final interpretation. These remain versioned experiment inputs or post-evidence decisions; no AI should fabricate an owner position.
- 2026-12-12 KST (time unspecified): owner approved the CP-02 initial design directions: six initial task periods with D=T, support D<T and phase offsets; SI-unit typed synthetic signals; initial Steady/Perception Burst/Logging Burst scenarios and separate Calibration/Training/Validation/Holdout partitions; AGX-calibrated CPU/GPU costs; bounded queues and separate deadline/freshness/TTL; newest-valid-first for queued AI work with equivalent baseline semantics; CLOCK_MONOTONIC; synthetic fallback targets of 30 ms detection + 20 ms transition = 50 ms total; and keeping implementation source in this project, initially under `common-platform/`.
  - Evidence: owner instruction captured in the preceding CP-02 work session; detailed mapping is in the [CP-02 decision table](../common-platform/CP-02-CONTRACT-PROPOSAL.md#6-owner-approved-directions-and-remaining-experimental-variables) and [safety plan](safety-plan.md).
  - Rationale and rejected alternatives: no additional rationale or rejected alternative was specified in the owner instruction; none is inferred here.
  - Impact: R-01 prototype and tests remain in `common-platform/`; synthetic values and timing uncertainty remain configurable/unmeasured. Revisit only after baseline/clock-calibration evidence or an explicit owner change.
For each entry: date/time KST, decision ID, owner or AI proposal, observed evidence, rejected alternatives, reasoning, impact and revisit trigger. Link ADR and run IDs.
Initial questions for owner review:
- Is reduced average traffic worth less headroom under bursty conditions?
- What is the minimum acceptable useful AI result rate and freshness when control needs resources?
- When is local execution worth the extra ECU resources, and which evidence is missing without a physical second node?
- What would make us abandon our own method in favor of standard algorithms?

## Decision discipline
Use requirements → hypothesis → baseline → root cause → intervention → measured comparison → counterexample → regression → conclusion. Plan experiments that can fail. If no bottleneck, do not manufacture one; update RQ and ADR. User reviews final conclusions; retain unsuccessful proposals. Use troubleshooting/TEMPLATE.md for actual incidents.
