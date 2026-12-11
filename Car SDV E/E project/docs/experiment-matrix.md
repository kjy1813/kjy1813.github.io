# Experiment design, preregistration and cross-track study

All conditions below proposed; freeze actual config/hardware after calibration. Isolated synthetic bench only. No results yet.

| ID | Question | Matched comparison | Primary output / guardrail |
|---|---|---|---|
| EXP-C0 | correctness/accounting | deterministic replay twice + tiny oracle | same functional output, all released jobs counted |
| EXP-C1 | instrumentation overhead | tracing off/on on identical workload | latency overhead, lost trace count, sampling interval |
| EXP-E1 | topology trade-off | distributed/domain/zonal at matched modeled resource budget | modeled link traffic, headroom, feasibility |
| EXP-E2 | allocation objective | nominal vs robust solver with same constraints and budget | held-out headroom, traffic penalty |
| EXP-E3 | algorithm contribution | robust solver, comm-aware greedy, proposed local search on same robust objective | feasible fraction, objective, bound/gap, wall time |
| EXP-E4 | generalization | unseen scenario/seed, resource and weight sensitivity | overload vs mean cost; no holdout tuning |
| EXP-E5 | model validity | expected logical bytes and local trace; calibration vs holdout | error/residuals, no physical link claim |
| EXP-S1 | causal interference | AI off/on; CPU/compute/memory-heavy workload; affinity control | execution vs queue delay, critical misses, thermal trace |
| EXP-S2 | CPU scheduler baseline | FIFO/static priority/EDF, OS tuning separate | P99, misses, overhead |
| EXP-S3 | adaptive admission | tuned fixed-rate grid, simple feedback, proposed | Pareto of AI goodput vs control miss/latency |
| EXP-S4 | ablation & unseen burst | remove predictor/hysteresis/lookahead; frozen holdout | marginal contribution, starvation and oscillation |
| EXP-S5 | integration regression | invalid/stale input, queue full, local process restart, no AI, overload | correct outputs and explicit terminal status; recovery time |
| EXP-X1 (optional) | interaction | 2×2 nominal/robust mapping × fixed/adaptive runtime | main effects and interaction; same scenario, map semantics |
| EXP-R1 | reproducibility | rerun from manifest at later session | comparable results with variability |

## Freeze checklist before final experiment
Primary metrics and minimum effect size, guardrails (output equivalence, AI minimum valid rate/age, noncritical starvation, resource limits), baseline version, workload and topology hashes, train/validation/holdout seeds, optimizer budgets, power/thermal and trace settings, statistical method, analysis script hash. Start with 8/16/32/64 logical endpoints where feasible and 30/70/90% achieved load bands; distinguish offered vs actual load. Calibration is not holdout. Choose a small main scenario matrix and add stress tests separately; not every combination necessary. Never tune on held-out set; if changed, reserve fresh holdout and disclose.

## Statistical & measurement discipline
At least five paired repetitions per main condition as starting point; randomize/alternate order, warm up, record individual runs, report median effect and spread, paired intervals if defensible (repetitions as independent units, not correlated messages). Need enough events for P99; report sample counts; max observed not WCET. Define test duration and drain policy. Stop if thermal throttling or trace loss invalidates comparison, record failed run and explicit repeat rule. Show zero baseline miss as absolute result, no relative divide by zero. Guardrails must be checked before selecting winning policy. Compare matched per-device baseline, not between-device hardware speed.
## Cross-track optional factorial
Freeze P1 mapping and P2 runtime independently; four combinations same workload, resources and instrumentation. Quantify interaction as (Y11−Y10)−(Y01−Y00) for consistently defined metric Y and report uncertainty. P1 map is a modeled placement, so single-host interaction is emulated. Do not double count combined gain as two independent improvements.
## Evidence register fields
ID, hypothesis and falsifier, requirement, planned contrasts, config/commit, run IDs, trace level (MODELED/EMULATED/AGX MEASURED/optional physical), absolute metrics and units, effect size, variance, guardrails, deviations, TS/ADR links, reviewer and outcome. Plots: ECUs×scenario load heatmap, traffic/headroom Pareto, objective/time/gap, P99 and misses vs offered load, goodput Pareto, timing breakdown and timeline with state changes.
