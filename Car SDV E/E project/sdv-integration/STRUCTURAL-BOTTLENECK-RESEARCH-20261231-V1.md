# PCAS and CFGR structural bottleneck research: V1

Status: **partial retrospective measurement and unimplemented research
proposals**. No new scheduling or mapping algorithm was implemented in this
stage. Existing R19, P07 and DEV01 files were not overwritten. New analysis
scripts and outputs reside in a separate private versioned evidence directory.
These synthetic development results are not safety, WCET, production,
hard-real-time, scientific novelty, or statistical generalization claims.

## DEV01: correctness is not performance

PCAS old/new decisions matched for 13,461 finite inputs; CFGR passed its
12-combination fixture oracle and matched 24 bounded development comparisons.
Those checks support finite correctness, not a speedup. In the separately
registered DEV01 timing screen, PCAS proposed/baseline median block ratio was
1.0140, with 3/10 faster blocks; CFGR was 0.9896, with 7/10 faster blocks.
Both were inconclusive under the predeclared thresholds. See
`PCAS-CFGR-SECOND-CYCLE-DEV01-RESULT-20261231.md` for full limitations.

## PCAS: R19 observational counts

The population is 240 R19 runs using normal PCAS, with selected and policy-WAIT
decisions included and no-ready idle excluded. These are pooled decisions, not
independent runs or per-run averages. The frozen R19 source is required to
interpret the fields; its budget was per decision, despite the preregistration
wording. No inference is made about other workload families.

| Measure | Count | Denominator / rate |
|---|---:|---:|
| Dispatch decisions | 56,160 | 56,160 |
| EDF fast path | 52,023 | 92.6335% of decisions |
| Forced defer | 4,132 | 7.3575% of decisions |
| EDF fallback | 5 | 0.0089% of decisions |
| Baseline future simulation entered and completed | 2 | 0.00356% of decisions |
| EDF retained after completed simulation | 2 | 100% of two completed simulations |
| Alternative selected | 0 | 0/56,160 decisions |
| WAIT selected | 0 | 0/56,160 decisions |
| Positive prediction steps | 29,414 | 52.3754% of decisions |

The five fallbacks consist of three `MISSING_FORECAST` before simulation and
two completed baseline simulations. Fast-path decisions do not enter baseline
simulation. A post-simulation forced-defer return would retain baseline loss,
but neither loss-bearing decision was forced defer. Therefore exactly two
decisions entered and completed baseline simulation in this R19 population;
the number of individual alternative and WAIT simulation calls is separate.
Positive steps are **not** simulation counts: they
include forecast preparation. Both completed simulations returned EDF; their
small denominator cannot establish that future prediction generally has no
value. Forced-defer decisions may or may not match EDF; exact overall
EDF-equivalence is unavailable without the contemporaneous candidate set.

The measured under-lock total decision-duration sums are 95,855,463 ns for
fast-path decisions, 2,579,962 ns for forced defer, and 30,944 ns for fallback.
Fast-path decisions therefore account for 97.35% of this population's summed
recorded decision duration. This is a **grouped outcome contribution**, not an
exclusive cost breakdown of EDF lookup, forecast preparation, simulation, or
other stages. Stage-specific times and instrumentation overhead were not
recorded and cannot be recovered from these sidecars. Timestamping, scheduler
state, tracing and workload affect these measurements.

## CFGR: P07 work and timing boundaries

P07 provides final route-evaluation counts and per-run internal solver and outer
process times, but not candidate identity histories, all issue causes, validator
time, first-feasible time, or best-improvement time. The following examples are
post-hoc size strata of ten runs each, two train inputs and five repeats per
size; medians are descriptive, not independent samples or causal scaling tests.

| Arm / functions | Median route evaluations | Median solver ms | Median outer process ms | Median paired outer-minus-solver ms | Limit rows |
|---|---:|---:|---:|---:|---:|
| combined full / 8 | 326 | 30.201 | 67.915 | 37.828 | 0/10 |
| combined full / 16 | 7,551 | 1,324.518 | 1,347.093 | 35.365 | 0/10 |
| combined incremental / 8 | 326 | 35.669 | 67.740 | 32.042 | 0/10 |
| combined incremental / 16 | 7,465 | 1,509.854 | 1,547.608 | 24.155 | 5/10 |

`outer-minus-solver` is computed per matched run before taking the median. It
is a boundary residual including setup, serialization, process lifecycle and
other outside-solver work, not a measurement of process startup alone. Inner
solver time is not validator-only time. The 16-function incremental stratum is
partly censored by the search cap. Input size, generated data and work count
change together; constraint density was not independently varied. These rows
suggest where profiling is useful but do not establish an asymptotic law or
equal-work speed comparison.

### Requested metrics not recoverable from retained records

- PCAS exclusive phase times and per-phase fractions of decision cost.
- CFGR unique and repeated complete candidates, causes of rejected candidates,
  repeated identical failure causes, validator-time fraction, and
  time-to-first-feasible/time-to-best.
- Effects of independently varied constraint density and the observer overhead
  of new instrumentation.

These values are **not measured**, not zero. A complete answer requires a new
opt-in observational trace at actual prediction call sites and both CFGR
candidate-evaluation sites, with exact assignment-plus-route identity,
per-candidate issue codes and incumbent timestamps. Record trace drops and
compare observer-on/off paths and overhead. Because added instrumentation may
change a wall-limited search, structural and timing runs must be distinguished.
An additional separately preregistered `gprof` diagnostic did not resolve
them: the F=8 process accumulated no CPU sample, and F=16 accumulated only
three 10 ms samples. Instrumented whole-process function call counts were
150 `validate_mapping` calls for 74 route evaluations at F=8 and 550 calls for
274 evaluations at F=16; they include input validation and cannot be interpreted
as rejected-candidate counts. The sampled percentages are too coarse to report
as a validator-time share. Instrumented execution may perturb timing, and no
observer-on/off overhead comparison or density experiment was performed.

A distinct longer `-pg` diagnostic at F=16, group size four, completed 10,068
route evaluations and reported 2,601.384 ms internal search wall time. `gprof`
counted 20,140 process-wide `validate_mapping` calls. Its instrumented call
graph reported 48.3% inclusive sampled CPU attribution to that function, or
approximately 0.52 of 1.08 sampled CPU seconds. This is a
coarse instrumented call-graph attribution, including input-validation calls,
not the requested exact validator/search wall-time share; shared-library and
observer effects were not independently measured. The original short profiles
and this later diagnostic are kept separately. A separate uninstrumented run
matched status, objective and logical counters, but full mapping equivalence and
instrumentation overhead were not measured in that check.

## PCAS candidate research directions: not implemented

1. **Loss-preserving screen before counterfactual simulation.** Test a
   sufficient bound for the existing loss and tie semantics, not merely EDF
   feasibility. Expected effect: avoid simulations in threat-heavy workloads;
   current R19 has only two, so benefit there is bounded. Cost: bound checks
   and possible extra state. Feasibility: moderate, requiring proof and full
   differential testing. Failure: a feasibility-only test can miss a better
   WAIT or alternative, and a cheap screen can cost more than simulation. EDF
   feasibility analysis already exists; e.g. [Zhang et al.](https://doi.org/10.1109/TC.2009.58).
2. **Dependency-aware shared counterfactual timeline.** Reuse a baseline
   prefix or suffix only until exact scheduling-state divergence. Expected
   effect: less repeated simulation when alternatives share a long trace.
   Cost: provenance, state snapshots, invalidation and memory. Feasibility:
   medium/low given tie and forecast interactions. Failure: early divergence,
   hidden state, or incorrect invalidation can make it slower or wrong.
   Updateable simulation is prior art: [Ferenci et al.](https://doi.org/10.5555/564062.564080).
3. **Sensitivity-guided evaluation with an exact fallback.** Estimate which
   alternatives are likely to affect the chosen loss, but keep exhaustive
   evaluation unless a sound bound justifies omission. Expected effect: better
   allocation of bounded prediction work on larger backlogs; no guaranteed
   benefit when only one forecast is exposed. Cost: bounds and ranking overhead.
   Failure: the sensitivity target may not match PCAS's lateness-plus-wait
   objective, and unproved pruning would change decisions. EDF sensitivity is
   established prior art: [Zhang et al.](https://doi.org/10.1109/RTCSA.2010.12).

## CFGR candidate research directions: not implemented

1. **Dependency-scoped incremental validation with explanations.** Recheck
   only constraints affected by changed assignments/routes and retain a full
   validator fallback. Expected effect: reduced validation work when changes
   are local. Cost: dependency maps, state maintenance and explanations.
   Feasibility: medium; validation phase ordering must remain correct. Failure:
   global constraints or missed dependencies erase savings or admit invalid
   mappings. Incremental propagation is established: [Schulte and Stuckey](https://arxiv.org/abs/cs/0611009).
2. **Typed failure signatures and exact duplicate accounting.** Learn only
   failures with complete dependency footprints and a bounded lifetime; first
   determine how often exact identities or sound failure classes recur.
   Expected effect: avoid repeat validator work on repeated failures. Cost:
   key construction, memory, invalidation and collision-safe comparison.
   Feasibility: medium/low until failure locality is measured. Failure: same
   assignment with a different route can be feasible, and weak or unsafe keys
   either yield no benefit or incorrectly prune. Generalized no-goods are prior
   art: [Katsirelos and Bacchus](https://aaai.org/Papers/AAAI/2005/AAAI05-062.pdf).
3. **Cost-aware bounded frontier with accountable widening.** Rank groups by
   measured validator cost and constraint signal, preserving explicit budgets
   and retaining a baseline/full-search comparator. Expected effect: earlier
   feasible or better solutions under a fixed wall budget. Cost: profiling,
   frontier storage and extra ordering work. Feasibility: medium; unlike an
   equivalence-only optimization it deliberately changes visitation order.
   Failure: an inaccurate ranking delays the only feasible solution or worsens
   objective; bounded search cannot be called complete. Its hypothesis must be
   tested against ordinary multi-search and established bounded search, e.g.
   [Sachenbacher and Williams](https://ijcai.org/proceedings/2005/211).

The specific combinations and guarantees above are hypotheses. None of the
component ideas is asserted to be new, and no predicted speedup percentage is
supported by the available measurements.
