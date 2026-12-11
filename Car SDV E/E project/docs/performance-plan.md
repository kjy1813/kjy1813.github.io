# Performance-first engineering plan

Status: DRAFT / no measured improvements. User objective: produce defensible, resume-worthy performance improvements in two independent tracks by 2027 recruitment. Implementing technologies alone is not a success criterion.

## Research cycle
Baseline -> instrumentation -> observed bottleneck -> causal hypothesis -> proposed design -> implementation -> matched comparison -> ablation -> regression -> review. Keep unsuccessful experiments and alternative approaches. Select one primary contribution per track; secondary improvements optional.

## Candidate targets (not measured, not promises)
| Track | Metric | Initial ambition vs baseline |
|---|---|---|
| P1 | Inter-node communication bytes/s | 20–40% reduction |
| P1 | End-to-end P99 latency | 20–40% reduction |
| P1 | Peak node CPU utilization | 15–30% relative reduction |
| P1 | Deadline miss rate | 50–80% relative reduction if baseline nonzero |
| P1 | Functions impacted by same defined failure | 30–50% reduction |
| P1 | Mapping solve time and objective gap | characterize quality/time trade-off |
| P2 | Critical valid-result-delivery response P99 latency | 30–50% reduction |
| P2 | Service deadline-miss rate | >=80% relative reduction if baseline nonzero |
| P2 | Control completion jitter | 40–60% reduction |
| P2 | Gateway processing latency | 20–40% reduction |
| P2 | Equivalent-coverage regression elapsed time | >=50% reduction |
| P2 | Detection / fallback | meet verified bench requirements |
| P2 | AI throughput and output quality | minimize loss; set guardrail after profiling |

Primary P1 candidate: traffic at equal function semantics, hardware budget and constraints vs communication-aware greedy; validate against solver bounds and physical traces where available. Primary P2 candidate: P99 valid-result-delivery response latency plus service deadline-miss rate vs static priority and EDF as well as FIFO, with fixed offered workload. Work-completion P99 is a separate diagnostic metric. Choose and freeze primary KPI, scenarios, statistical method, meaningful improvement threshold and non-regression guardrails after baseline, before evaluating proposed implementation. Targets may be revised with ADR and reason; never retroactively redefine success around favorable results.

## Fair comparison
- Same input, seed, offered workload, hardware budget, power/thermal conditions, output semantics and test coverage. Record deliberate changed variables.
- P1: manual placement, communication-aware greedy, MILP/CP-SAT with time limit and gap; compare feasible solutions, report failures and costs. Separate simulated/modelled metrics from bench measurement.
- P2: FIFO, static priority, EDF, tuned standard Linux policy as appropriate; compare proposed algorithm and ablations. Report the unique-job service deadline-miss rate separately from exactly-once `COMPLETED_ON_TIME`/`LATE`/`DROPPED`/`EXPIRED`/`UNFINISHED_AFTER_DRAIN` counts. Report per-class throughput, AI quality, CPU/GPU utilization and low-priority starvation.
- For each main condition use paired repeat runs (initial minimum five), enough observations for tail statistics, fixed warmup, randomized/alternating order and report variability/confidence intervals where defensible. Retain raw artifacts and outliers; no selective exclusion.
- For lower-is-better metric, relative improvement = (baseline - proposed) / baseline * 100%. For throughput, (proposed - baseline) / baseline * 100%. Report absolute values and units; if baseline zero, do not calculate relative reduction. For miss rate report percentage-point change too.
- Service deadline-miss count = unique released jobs with no valid result delivered at or before the job's absolute deadline; rate = count / released count (undefined for zero releases). This may overlap terminal-loss statuses, but each job contributes at most once to the miss count; never add miss count to terminal counts. Dropped, expired, and unfinished must still be reported as separate terminal outcomes.
- Time sync uncertainty, observed vs modeled metric, measurement overhead, hardware and software version must be reported. Observed maximum is not a proven worst-case bound.
- Automated validation claims: equal test scope and acceptance criteria; record wall-clock time, active human time, setup overhead and detection coverage separately.

## Resume-grade exit gate
A claim is VERIFIED only if the evidence shows a real bottleneck and causal explanation, comparable credible baseline, own technical contribution, meaningful improvement under frozen conditions, uncertainty/replicates, guardrails and regression outcome, raw run IDs and commit/config, limitations, and independent review. One verified claim per track is a target, not guaranteed. If targets are missed, keep actual results; revise solution or narrow scope honestly. No certification or production-level claim.
See achievement-register.md and troubleshooting/README.md.

## Primary hardware attribution (ADR-0002)
Primary evidence for P1 and P2 comes from Jetson AGX Orin. Record AGX-specific environment, power mode, clocks and thermal state; compare baseline and proposed on the same AGX before reporting % improvement. A single-host virtual network can validate algorithmic/functional effects but not actual cross-node wire timing. Optional Nano/MCU/PC results form supplementary platform-specific studies with separately repeated baseline/proposed pairs. Hardware expansion is not required to mark an AGX-validated claim VERIFIED when evidence level and limitations are clear.

## v0.2 primary comparisons
P1: nominate held-out worst-scenario peak normalized utilization or modeled overload margin as primary, with weighted inter-node traffic and feasibility guardrails; freeze after baseline. Nominal-vs-robust objective comparison and same-objective algorithm comparison are separate. P2: nominate critical service deadline-miss rate/P99 at fixed valid AI Goodput, or maximum valid AI Goodput at a fixed control deadline-miss bound; compare Pareto frontiers and fixed-rate operating points. Freeze target/control tolerance after profiling, before final evaluation. Previously listed % targets remain ambitions, not promised outcomes. See experiment-matrix.md.
