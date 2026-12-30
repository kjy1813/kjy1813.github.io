# PCAS implementation (2026-12-31)

**Status: public, sanitized, descriptive.** This document describes the PCAS
policy currently implemented in the runtime. PCAS is an experimental selector,
not a claim of novelty, safety, schedulability, WCET, production readiness,
real-time behavior, security, or performance improvement.

## Decision path

At each dispatch decision, the runtime:

1. Orders queued work by EDF (earliest deadline, then enqueue order). A
   candidate's configured execution cost is an input estimate, not measured
   WCET.
2. Checks the forced-defer cap. The age starts at the request's
   **actual-release timestamp**, not at the first time PCAS deferred it. If the
   cap has expired, the oldest actual-release age is selected immediately.
3. Uses the release forecast index to identify one most-constrained forecast in
   the configured lookahead. For PCAS, the index ranks forecasts by guarded
   latest-start time, then release time, then forecast index. The dispatch
   decision receives at most this one forecast; it does not construct a
   forecast chain.
4. Applies the risk/forecast gate. Missing, stale, low-confidence, invalid, or
   otherwise uncertain forecast/cost information selects EDF fallback. A safe
   current EDF candidate with no active forecast threat takes the EDF fast path,
   unless the no-risk-gate intervention disables that fast path.
5. When counterfactual work is needed, simulates a non-preemptive EDF timeline
   containing the queued candidates and the selected forecast. The simulation
   uses each job's configured cost plus the guard. It evaluates the current EDF
   choice, each permitted alternative first choice, and a bounded WAIT wake-up
   when a threat exists.

The selected action is the strictly lowest predicted loss. An alternative must
beat current EDF and be no worse than WAIT. WAIT must beat current EDF and be
strictly better than an available alternative. Otherwise PCAS selects EDF (or
the forced-defer result). Equal deadlines and equal losses are resolved by
enqueue order; forecast ties use release time and forecast index. This makes
the selector deterministic for equal inputs.

## Forecast and loss model

For a forecast, guarded latest start is:

```text
deadline - (estimated cost + guard), saturated at zero
```

The predicted timeline repeatedly chooses the released, incomplete job with
the earliest deadline and enqueue-order tie-break, advances by
`estimated_cost + guard`, and accumulates lateness when finish exceeds the
deadline. The reported predicted loss is that accumulated lateness plus
`simulation_start - now`; therefore a WAIT simulation also charges its time
until the wake. The implementation records separate current-EDF,
alternative, and WAIT loss fields in PCAS telemetry. This is a policy loss
metric, not an application utility, deadline guarantee, or measured execution
time.

Every prediction step is charged to the shared per-decision prediction-step
budget. Forecast preparation, candidate scanning, timeline selection and
release advancement all consume the same counter. On actual exhaustion, PCAS
returns the current EDF candidate with `FALLBACK_EDF / BUDGET_EXHAUSTED`; it
does not continue with an unbounded or partial prediction.

Configured confidence is accepted only at the fixed runtime threshold, but its
calibration is **unverified**. Missing observation/confidence metadata and
confidence below the configured threshold are `FORECAST_UNCERTAIN`; an aged
forecast is `FORECAST_STALE`. The current implementation has no chain metadata
or chain predictor. Confidence and cost values remain configured assumptions.

## Actions and CLI interventions

The normal CLI policy name is `pcas`. The following intervention names are
also accepted and retain an EDF fallback:

| CLI name | Exact change | Fallback/marker still present |
|---|---|---|
| `pcas-no-counterfactual` | Disable counterfactual simulation. | EDF with `COUNTERFACTUAL_DISABLED` (or `BUDGET_EXHAUSTED` when the configured counterfactual budget is zero). |
| `pcas-no-risk-gate` | Suppress the safe-EDF risk-gate fast path. | EDF with `RISK_GATE_DISABLED` when that path would otherwise be used. |
| `pcas-no-alternative` | Do not evaluate alternative first choices. | WAIT can report `ALTERNATIVE_DISABLED`; otherwise EDF reports that reason. |
| `pcas-no-wait` | Do not select WAIT. | EDF reports `WAIT_DISABLED` if no alternative wins. |
| `fixed-guard-no-wait` | Applies to `fixed-guard`, not PCAS; suppresses fixed-guard WAIT. | EDF with `WAIT_SUPPRESSED`. |

`fixed-guard-no-wait` is therefore a valid fixed-guard suppression
intervention, but it is not a PCAS no-WAIT mode. The CMake ablation fixture
checks the policy name and the corresponding observable marker.

## Runtime and artifact compatibility

The runtime accepts PCAS only with one worker, `same-release-batch`, bounded
lookahead/jitter/guard/max-defer values, positive stale-age and prediction
budgets, and the required configured cost estimates. These are CLI validation
constraints, not claims about a general deployment.

`decisions.csv` remains the stable `decisions.v1` 17-column dispatch schema.
PCAS-only action, fallback, loss, candidate-count, and prediction-budget
telemetry is written to the separate `decisions.pcas.v2.csv` sidecar. Historical
`decisions.pcas.v1.csv` artifacts with 25 persisted columns remain readable;
consumers must use the versioned artifact declared by `manifest.json`, not infer
PCAS columns from `decisions.csv` or from a filename guess.

The public CMake fixtures are:

- [`tests/runtime_scheduler_tests.cpp`](tests/runtime_scheduler_tests.cpp) for
  fast path, alternatives, WAIT, loss ordering, uncertainty and budget cases.
- [`tests/runtime_baseline_pcas.cmake`](tests/runtime_baseline_pcas.cmake) for
  sidecar schema, configured-unverified confidence, uncertainty and exhausted
  step-budget fallback.
- [`tests/runtime_baseline_pcas_ablations.cmake`](tests/runtime_baseline_pcas_ablations.cmake)
  for all named interventions and their markers.
- [`tests/runtime_baseline_release_policy.cmake`](tests/runtime_baseline_release_policy.cmake)
  for fixed-guard WAIT telemetry and the invalid lookahead/guard boundary.

## R19 evidence and limits

R19 measured the frozen revised source on sanitized synthetic workloads. The
PCAS arm's observed active-process CPU summaries were:

| Stratum | Active CPU %, median [min, max] |
|---|---:|
| calibrated-moderate | 71.5066 [42.4523, 77.5956] |
| collision | 71.3815 [53.1777, 76.7055] |
| low-stagger | 14.6258 [8.7164, 15.7035] |
| mixed-cost | 48.8076 [40.5081, 49.6117] |
| near-candidate | 78.9475 [76.8908, 84.8364] |

Here, active CPU is process CPU time divided by the active outer wall bracket;
the bracket endpoints are paired samples, not simultaneous measurements, and
the value is not system-wide utilization. R19 observed a maximum of 61
prediction steps per decision and no configured budget exceedance. The
preregistration wording called the 10,000-step value per-run, while the code
resets it per decision; this per-run wording deviation is retained here.

R19 found mixed descriptive p99/miss ranges against EDF, fixed-guard,
release-EDF and cost-slack, zero PCAS WAIT events in that packet, and no global
PCAS improvement. Four prior rounds were preserved, but the R19 comparison
remains subject to single-host scheduling, fixed schedules, freshness
censoring, descriptive matched-pair summaries, percentile-convention ambiguity,
and a per-run wording deviation. It does not prove improvement, component
contribution, security, real-time behavior, or vehicle behavior.

Evidence: [`PCAS-R19-REVISED-RESULT-20261231.md`](PCAS-R19-REVISED-RESULT-20261231.md),
[`src/runtime_policy.cpp`](src/runtime_policy.cpp),
[`src/runtime_forecast_index.cpp`](src/runtime_forecast_index.cpp),
[`include/sdv/runtime.hpp`](include/sdv/runtime.hpp), and the CLI/output
implementation linked above. No private paths, seeds, host identifiers, raw
logs, performance settings, or git metadata are included here.
