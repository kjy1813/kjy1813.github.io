# R-05 SciPy versus scenario-aware constructive/move/swap comparison

Status: PASS as a bounded synthetic comparison with negative candidate-quality evidence. No generalized performance or superiority claim.

## Protocol integrity

- One serial observation for each algorithm/objective/size condition: 16 train runs across 8/16/32/64 functions, nominal and robust.
- Same `sized-v1` source seed 101, model provider, hard constraints, topology, finite ordered routes, weights, scales and 30-second internal budget per pair.
- All 16 incumbents passed the unchanged C++ validator and were frozen through one artifact schema. The commitment records file hashes before holdout selection.
- New seed `6364487958382037538` was selected from OS randomness only after the candidate commitment and was absent from the repository before reveal. This is process separation, not a statistical-independence or secrecy claim.
- Every unchanged artifact replayed exactly once. All source/topology/objective/fixture/candidate/source-validation and holdout identity checks passed. All 16 holdout outcomes were feasible; no infeasible or operational outcomes occurred.
- Published seed 303 was not reused as the holdout. It remains earlier validation evidence only.
- Manual QA after the experiment found and fixed only the adapter's `--help` dispatch. `source-hashes.txt` preserves both the benchmark-executed and final help-fixed script hashes; no candidate, benchmark result or holdout replay was changed or rerun.

## Train results

| Objective | F | SciPy status / objective | SciPy bound / gap | SciPy process s | Heuristic objective | Heuristic process s / internal ms | Heuristic vs SciPy |
|---|---:|---:|---:|---:|---:|---:|---:|
| nominal | 8 | exact / 2,481,926,000,000 | 1,240,963 / 0 | 0.65 | 2,621,192,000,000 | 0.20 / 4.10 | +5.611% |
| nominal | 16 | exact / 4,944,132,000,000 | 2,472,066 / 0 | 0.70 | 5,320,458,000,000 | 0.17 / 14.49 | +7.612% |
| nominal | 32 | exact / 9,730,480,000,000 | 4,865,240 / 0 | 3.03 | 10,452,874,000,000 | 0.22 / 56.61 | +7.424% |
| nominal | 64 | limit / 19,186,636,000,000 | 9,522,834 / 0.7347% | 30.62 | 20,809,356,000,000 | 0.42 / 250.47 | +8.458% vs incumbent |
| robust | 8 | exact / 2,808,606,000,000 | 1,404,303 / 0 | 0.62 | 2,947,812,000,000 | 0.20 / 4.24 | +4.956% |
| robust | 16 | exact / 5,462,544,000,000 | 2,731,272 / 0 | 0.59 | 6,000,918,000,000 | 0.17 / 14.60 | +9.856% |
| robust | 32 | exact / 10,808,462,000,000 | 5,404,231 / 0 | 3.34 | 11,681,294,000,000 | 0.22 / 56.60 | +8.075% |
| robust | 64 | limit / 21,239,868,000,000 | 10,578,914 / 0.3863% | 30.62 | 23,112,826,000,000 | 0.41 / 249.04 | +8.818% vs incumbent |

All objectives have denominator 3,000,000,000,000. The heuristic reported `candidate_found`, `locally_optimal=true`, no global bound/gap, 24/48/96/192 candidate evaluations, and no improving move or swap on this fixture. At F=8 the complete finite-route oracle matched SciPy and rejected heuristic objective equality for both objectives. This directly shows that move/swap local optimality did not imply finite-route global optimality.

## Post-freeze holdout

All 16 fixed candidates remained feasible. The heuristic objective exceeded the paired SciPy candidate by 3.664% to 10.841% on the distinct holdout. At F=64 this comparison is against SciPy's bounded train incumbent, not a proven optimum. Raw holdout JSON preserves exact objectives and all identity checks.

## Timing semantics and limitations

Both methods received a 30-second internal limit, but their clocks start at different boundaries. SciPy's HiGHS timer starts after Python startup, provider model generation/parsing and MILP construction. The C++ search timer starts after process startup, CLI parsing and fixture generation. BusyBox process elapsed includes those excluded costs for both, so process time is reported separately and no strict equal-end-to-end-budget claim is made.

This is a single, order-fixed observation on one deterministic, synthetic four-node chain family under dynamic AGX clocks. There are no repeats, confidence intervals, randomized order, calibrated vehicle workload, full route-space proof, physical network measurements or statistical-independence evidence. The heuristic quality result is negative on every pair; no post-reveal tuning or rerun was performed. The study supports only the bounded conclusion that, on these instances, the current constructive/move/swap implementation found validated candidates much faster in observed process time but with higher objective than SciPy's exact or bounded incumbent.
