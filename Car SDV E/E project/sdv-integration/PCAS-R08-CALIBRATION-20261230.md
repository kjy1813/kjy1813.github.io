# PCAS track: R08 calibration result and prior-art boundary

Status: `PUBLIC SANITIZED`, calibration evidence only. A PCAS prototype is under
development; this note does not claim originality, causality, schedulability, or
hard-real-time behavior. The R08 result is a release/calibration artifact, not
the separate R07 Debug result.

## Reconciled R08 result

Evidence basis: corrected `R08-lifecycle-cpu-report-20261230/REPORT.md` (raw
evidence remains private and is not linked from this public note). This note
adds no benchmark, source-repository, or system change.

R08 used 80 jobs per stream, a 6 ms offered period, and a 2 ms phase span.
The schedule-derived interval is 482 ms (first scheduled release through last
scheduled release plus one period). Worker offered U is the sum, over three
streams, of each stream's mean worker CPU interval divided by 6 ms. `active CPU %` is manifest active process CPU divided
by active outer-bracket wall; `full-child CPU %` is external child user+system
CPU divided by runner elapsed. These are different estimators.

`p99 runs` is the number of runs with a usable within-run p99, not the number
of jobs. Each run offered 240 jobs; level 4 EDF had 10 stale results across
six runs. The table reports the median of six per-run floor-index p99 values;
`censor` counts excluded results across the 1,440 offered jobs in each arm.

| level | work | policy | worker U CPU | worker U wall | active CPU % | full-child CPU % | p99 ns | p99 runs | censor | deadline misses |
|---:|---:|---|---:|---:|---:|---:|---:|---:|---|---:|
| 1 | 35000 | edf | 0.120856 | 0.121121 | 14.303 | 20.527 | 341029 | 6 | 0 | 0 |
| 1 | 35000 | fixed-guard | 0.121121 | 0.121182 | 14.452 | 21.002 | 427094 | 6 | 0 | 0 |
| 2 | 140000 | edf | 0.472485 | 0.475806 | 48.950 | 49.603 | 1195936 | 6 | 0 | 0 |
| 2 | 140000 | fixed-guard | 0.468846 | 0.470250 | 49.094 | 49.854 | 1272737 | 6 | 0 | 0 |
| 3 | 240000 | edf | 0.697798 | 0.702841 | 70.739 | 67.752 | 2697892 | 6 | 0 | 0 |
| 3 | 240000 | fixed-guard | 0.718816 | 0.720805 | 73.038 | 70.320 | 3118298 | 6 | 0 | 0 |
| 4 | 310000 | edf | 0.784708 | 0.786425 | 79.116 | 73.770 | 4338457 | 6 | 10 | 21 |
| 4 | 310000 | fixed-guard | 0.746921 | 0.749159 | 75.528 | 72.055 | 3261371 | 6 | 0 | 0 |
| 5 | 380000 | edf | 0.765482 | 0.766798 | 77.241 | 73.113 | 3095049 | 6 | 0 | 0 |
| 5 | 380000 | fixed-guard | 0.766836 | 0.768162 | 77.639 | 73.802 | 3602064 | 6 | 0 | 0 |

All R08 run statuses were `PASS`, 60/60. This is a count, not a causal or
saturation conclusion. Host frequency, thermal, and load were sampled before
and after runs, not continuously controlled; raw host values remain private.
There were 15 missed source samples across R08, retained as `MISSED`, and zero
unknown freshness outcomes. There is no independent prelaunch timestamp or
authenticity attestation. No E/E holdout was used.

R07 Debug's 60/60 result is separate evidence and is not pooled with R08.
R06's one pre-work parse failure is preserved and is not
silently converted into a valid R08 sample. No R03/R04 raw packet is changed.

## Prior-art comparison (summary, not an originality claim)

The proposed PCAS boundary overlaps established scheduling and constrained
search ideas. It must be compared against these works rather than described as
new by name:

- Ekelin, *Clairvoyant Non-Preemptive EDF Scheduling* (ECRTS 2006),
  [IEEE DOI](https://doi.org/10.1109/ecrts.2006.7). Known-execution-time
  non-preemptive EDF is related, but current forecast cost is not clairvoyant
  execution time or WCET.
- Nasri and Fohler, *Non-work-conserving Non-preemptive Scheduling:
  Motivations, Challenges, and Potential Solutions* (ECRTS 2016),
  [IEEE DOI](https://doi.org/10.1109/ecrts.2016.11). Non-work-conserving
  deferral is directly relevant to any guarded wait/fallback comparison.
- Zhao et al., *Real-Time Scheduling with Predictions* (RTSS 2022),
  [IEEE Xplore](https://ieeexplore.ieee.org/document/9984790) and
  [DOI](https://doi.org/10.1109/rtss55097.2022.00036). Prediction-aware
  scheduling overlaps the proposed forecast/confidence path.
- Dechter, *Enhancement schemes for constraint processing: Backjumping,
  learning, and cutset decomposition* (1990),
  [Elsevier DOI](https://doi.org/10.1016/0004-3702(90)90046-3). Constraint
  propagation/search is prior art for risk and dependency reasoning.
- Shaw, *Using Constraint Programming and Local Search Methods to Solve
  Vehicle Routing Problems* (CP98, 1998),
  [Springer DOI](https://doi.org/10.1007/3-540-49481-2_30). Large
  Neighborhood Search is a prior constrained-repair/search pattern.
- Mladenovic and Hansen, *Variable neighborhood search* (1997),
  [Elsevier DOI](https://doi.org/10.1016/S0305-0548(97)00031-2). Variable
  neighborhoods are prior heuristic-search art.

The comparison identifies overlap and different execution models only. Any
PCAS performance benefit remains unproven until separately reviewed with frozen
calibration/validation and an unseen holdout. No copyrighted text is reproduced.
