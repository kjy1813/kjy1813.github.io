# Technical report and owner conclusion template

Status: template, not a completed conclusion or claim. Separate P1 and P2 reports and portfolio; optional combined discussion.

## Report structure
1. Motivation and problem: why it matters in SDV/E/E; what baseline actually did.
2. Requirements and scope: vehicle functions, constraints, evidence class, AGX setup.
3. Prior art and alternatives: what already exists, why selected baseline is fair.
4. Observation and diagnosis: raw traces, controlled intervention, failed attempts and uncertainty; link TS IDs.
5. Design: own contribution, objective/algorithm, rejected choices, assumptions and complexity.
6. Implementation: interfaces, code responsibility, third-party components, testability.
7. Results: baseline/proposed absolute values, units, relative changes, variability, guardrails, holdout and ablation; raw evidence.
8. Counterexample: where method loses, overload/infeasible cases, residual risk, observed max vs guarantee.
9. Decision and implications: when to centralize/distribute or throttle/admit, supported by evidence. What additional hardware/validation would be required.
10. Reproducibility: commit/config/raw run IDs, scripts and commands; no private data.

## Owner viewpoint worksheet (owner fills or explicitly approves after reviewing evidence)
- My original assumption: [owner statement]
- What evidence changed my view: [run/TS IDs and interpretation]
- My choice vs rejected alternative: [reason and trade-off]
- My conclusion: [conditional decision rule tied to measured bounds, not generic industry slogans]
- When my solution should NOT be used: [counterexample and conditions]
- Next iteration: [specific missing evidence]

P1 candidate discussion (not predetermined): if robust placement gives meaningful held-out margin at acceptable nominal traffic, prefer scenario-aware allocation for bursty functions; if nominal is sufficient, prefer simpler nominal design. Report measured decision boundary and whether local functions avoid modeled communication/overload. Physical failure independence not established on AGX.
P2 candidate discussion (not predetermined): if adaptive admission improves useful AI/control Pareto frontier, use only under measured variable contention; if fixed rate/affinity dominates or prediction overhead hurts, prefer simpler policy. No hard-real-time or production safety claim.

## Portfolio acceptance
Each verified claim states actual problem, own solution, absolute before/after, units and percent, conditions, test evidence and limitations. If metric is modelled, say modeled. If no improvement, do not put fabricated result on resume; record failed hypothesis and validated alternatives. Owner approval required for personal conclusion. ACH register only VERIFIED claims.
