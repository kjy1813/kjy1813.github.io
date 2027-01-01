# R-05 SciPy versus scenario-aware constructive/move/swap comparison

Status: CORRECTED / PASS as a bounded synthetic comparison with negative candidate-quality evidence. This canonical summary supersedes `summary-v1-uncorrected.md`, which mixed C++ numerator units with raw reduced-unit SciPy bounds. Raw records, candidates, preregistration and outcomes are unchanged.

## Correction and protocol evidence

- `results-v1-uncorrected.json` and `summary-v1-uncorrected.md` preserve the prior derived files under their original SHA-256 values. See `provenance-correction.md`.
- One serial observation was recorded for each algorithm/objective/size condition: 16 train runs across 8/16/32/64 functions, nominal and robust.
- Same `sized-v1` source seed 101, model provider, hard constraints, topology, finite ordered routes, weights, scales and 30-second internal budget per pair.
- All 16 incumbents passed C++ validation and all 16 unchanged holdout evaluations were feasible with identity checks passing.
- The claimed candidate-commitment-before-holdout-reveal order and timestamps are operator-authored records only. No external timestamp, signed log, append-only service or independent observer verifies that chronology. It must not be described as externally proven separation.
- Distinct seed `6364487958382037538` is not a statistical-independence or secrecy claim. Published seed 303 was not used as this run's holdout.
- The file named by the asserted benchmark-executed adapter hash was not archived, and no patch from it to the final source was found. Therefore the executed preimage and the prior “help-only” characterization are not independently verifiable. Raw command/output and frozen candidate records remain available, but exact executed adapter-source reconstruction is unavailable.

## Unit-correct train results

The raw SciPy fields `solver_objective` and `mip_dual_bound` are in reduced integer objective units. Every record reports `solver_objective_scale_divisor=2,000,000`. The comparable bound below is exactly `raw bound × 2,000,000`, in the same C++ objective-numerator units as the incumbent. Every objective denominator is 3,000,000,000,000.

| Objective | F | Status | Incumbent numerator | Raw bound (reduced units) | Divisor | Bound numerator-equivalent | Gap | Process s | Heuristic numerator | Heuristic process s / internal ms | Heuristic vs SciPy |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| nominal | 8 | exact | 2,481,926,000,000 | 1,240,963 | 2,000,000 | 2,481,926,000,000 | 0 | 0.65 | 2,621,192,000,000 | 0.20 / 4.10 | +5.611% |
| nominal | 16 | exact | 4,944,132,000,000 | 2,472,066 | 2,000,000 | 4,944,132,000,000 | 0 | 0.70 | 5,320,458,000,000 | 0.17 / 14.49 | +7.612% |
| nominal | 32 | exact | 9,730,480,000,000 | 4,865,240 | 2,000,000 | 9,730,480,000,000 | 0 | 3.03 | 10,452,874,000,000 | 0.22 / 56.61 | +7.424% |
| nominal | 64 | limit | 19,186,636,000,000 | 9,522,834 | 2,000,000 | 19,045,668,000,000 | 0.7347% | 30.62 | 20,809,356,000,000 | 0.42 / 250.47 | +8.458% vs incumbent |
| robust | 8 | exact | 2,808,606,000,000 | 1,404,303 | 2,000,000 | 2,808,606,000,000 | 0 | 0.62 | 2,947,812,000,000 | 0.20 / 4.24 | +4.956% |
| robust | 16 | exact | 5,462,544,000,000 | 2,731,272 | 2,000,000 | 5,462,544,000,000 | 0 | 0.59 | 6,000,918,000,000 | 0.17 / 14.60 | +9.856% |
| robust | 32 | exact | 10,808,462,000,000 | 5,404,231 | 2,000,000 | 10,808,462,000,000 | 0 | 3.34 | 11,681,294,000,000 | 0.22 / 56.60 | +8.075% |
| robust | 64 | limit | 21,239,868,000,000 | 10,578,914 | 2,000,000 | 21,157,828,000,000 | 0.3863% | 30.62 | 23,112,826,000,000 | 0.41 / 249.04 | +8.818% vs incumbent |

The heuristic reports no global dual bound or gap. At F=8 the complete finite-route oracle matched SciPy and did not match the heuristic for either objective; move/swap local optimality did not imply finite-route global optimality.

## Post-freeze holdout

All 16 fixed candidates remained feasible. The heuristic objective exceeded the paired SciPy candidate by 3.664% to 10.841% on the distinct holdout. At F=64 this comparison is against SciPy's bounded train incumbent, not a proven optimum. This correction does not alter any holdout value or evaluate holdout again.

## Timing semantics and limitations

Both methods received a 30-second internal limit, but their clocks start at different boundaries. SciPy's HiGHS timer starts after Python startup, provider model generation/parsing and MILP construction. The C++ search timer starts after process startup, CLI parsing and fixture generation. BusyBox process elapsed includes those excluded costs for both, so process time is reported separately and no strict equal-end-to-end-budget claim is made.

This is a single, order-fixed observation on one deterministic synthetic four-node chain family under dynamic AGX clocks. There are no repeats, confidence intervals, randomized order, calibrated vehicle workload, full route-space proof, physical network measurements, statistical-independence evidence, externally verified holdout chronology or archived executed-adapter preimage. The supported conclusion is limited to the recorded raw outcomes: current heuristic candidates had higher objective than SciPy's exact or bounded incumbents on these instances, with lower observed process elapsed.
