# Executable implementation plan (14 weeks, AGX first)

Target window from 2026-12-11 through 2027-03-18, recruiting date assumption only. All tasks planned. Do not block on optional Nano/MCU, full AUTOSAR or QNX. Work on current AGX; documents in current hub, code location to decide. Integrate small changes with tests, log TS cases and ADR decisions.

| Week | Deliverable | Acceptance and next gate |
|---|---|---|
| W1 Dec 11–17 | AGX-01 inventory, project scope, RQ and prior-art review | read-only environment manifest, baseline tool feasibility, owner review |
| W2 Dec 18–24 | R-01 schema, synthetic plant, function graph, topology and scenarios | config fixtures and oracle, freeze initial interface, no model ambiguity |
| W3 Dec 25–31 | R-02 local monotonic tracer, release generator, virtual ECU processes | deterministic replay, accounting/trace overhead test |
| W4 Jan 1–7 | R-03/06 independent mapping validator, FIFO/priority/EDF worker | tiny oracle, valid/invalid mapping, timing logs; baseline freeze |
| W5 Jan 8–14 | R-04 manual/greedy + nominal solver; versioned service registry | solver status, contract tests, exact semantics |
| W6 Jan 15–21 | R-07 AI workload and controlled contention experiments; gateway adapter | observed bottleneck or documented negative, initial TS diagnosis |
| W7 Jan 22–28 | R-04 robust solver, same-objective reference; R-08 tuned static AI rates | compare feasible baseline Pareto; freeze primary KPI/guardrail |
| W8 Jan 29–Feb 4 | R-05 proposed placement heuristic, R-08 simple feedback | independent validator; time-budget and matched workloads |
| W9 Feb 5–11 | P1 sensitivity/holdout prep; P2 calibrated admission, bounded in-flight | no hidden loss, policy tests and overhead |
| W10 Feb 12–18 | R-05/R-09 held-out comparisons, ablation, recovery regression | all raw runs retained, explicit failed hypotheses |
| W11 Feb 19–25 | repeat key scenarios, model validity/error, P2 goodput frontier | matched evidence, uncertainty, TS closure review |
| W12 Feb 26–Mar 4 | R-10 optional 2×2 interaction; optional physical extension only if core validated | no double-counting, reserve core experiment capacity |
| W13 Mar 5–11 | R-11 reproducibility, independent review, report/portfolio draft | traceability, claim status, limitations |
| W14 Mar 12–18 | owner conclusion review, demo and final archive | one meaningful claim per track is target, not guaranteed; honest negative results |

## Implementation order in detail
WP0 environment + schema (AGX-01/R-01): verify OS/solver availability, design job and signal formats, no mandatory board purchases.
WP1 correctness + traces (R-02): CMake targets, deterministic scenarios, timestamps, bounded logs, tests. Local transport abstraction. No optimizing before accounting is correct.
WP2 baselines (R-03/R-04/R-06/R-07): independent validator + exhaustive small oracle, manual/greedy/solver; FIFO/priority/EDF and control timing. Establish causal bottleneck. Freeze comparison and hypotheses.
WP3 proposed methods (R-05/R-08): implement minimal scenario-aware optimizer and adaptive admission. First compare simple versions, then only add complexity if evidence warrants. Each variant has tests/trace.
WP4 validation (R-09): holdout, ablation, negative cases, repeated runs and rollback/restart logic. Automated regression for each fixed issue. Record failed experiments and limitations.
WP5 presentation (R-11): P1/P2 separate reports; owner-approved conditional conclusion and resume claim; independent reproducibility review. Optional extensions separately labeled.

## Definition of done and cut order
P0: working shared AGX baseline, tested constraints/service semantics, credible comparisons, independently verified (or explicitly negative) result per track, raw data and scripts. P1: representative TensorRT workload if available, integration recovery, cross-track study. Cut OTA, extra middleware, physical expansion, advanced heuristics and nonessential UI before cutting strong baselines or repeatability. If AI interference absent, pivot to measured runtime issue through ADR. If robust optimizer no improvement, report the limits and compare standard solver; do not force novelty.
## Handoff
Task IDs in BACKLOG, branch ownership, code/config hashes, tests actually run, root cause, failures, next task; preserve log and trouble tickets. No user opinion invented; owner approves final decisions.
