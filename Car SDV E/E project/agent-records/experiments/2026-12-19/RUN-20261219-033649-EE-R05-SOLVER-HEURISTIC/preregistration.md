# R-05 finite-route solver versus scenario-aware search preregistration

Recorded at 2026-12-19 03:36 KST before any comparison run. The holdout seed has not been selected.

## Question and bounded scope

Compare the installed SciPy finite-route MILP baseline with the C++ scenario-aware constructive plus best-improving move/swap search on the same deterministic `sized-v1` train instances at 8, 16, 32 and 64 functions. Run both nominal and robust objectives. The model provider, train seed, topology, ordered finite routes, hard constraints, objective weights/scales and internal 30-second limit are identical within each objective/size pair.

This is one serial observation per condition on a restricted synthetic four-node chain family. It is not a repeatability study, statistical-independence claim, asymptotic result, global route-space proof, physical network result or architecture conclusion.

## Frozen protocol

- Base commit: `51cb1da9cbb36baf2534d830a184da3407cf8654`, with preexisting local heuristic changes plus the tested local-search frozen-artifact adapter. Exact source-file and dirty-diff hashes will be captured in the manifest.
- Build: Release GCC 13.3.0, workspace-local CMake 3.28.3/Ninja 1.11.1, `/tmp/zonal-sdv-r05-compare-build`; no install or global/runtime change.
- Runtime: AGX Orin/aarch64, Linux 6.8.12-1021-tegra, Python 3.12.3, installed NumPy 1.26.4/SciPy 1.11.4, `taskset -c 8-11`.
- Fixed source: partition `train`, seed `101`, scenario weight 1, CPU weight 10, traffic weight 1, CPU scale 1,000,000 ppm, traffic scale 1,000,000 bytes/s.
- Ordered matrix: nominal sizes 8/16/32/64, then robust sizes 8/16/32/64; within each pair SciPy first and C++ local search second. One process at a time; no other benchmark is running per owner instruction.
- Internal budget: SciPy `time_limit=30` seconds and requested MIP gap 0.0; heuristic `maximum_wall_time_ms=30000`, `maximum_candidate_evaluations=1000000000`, `maximum_local_search_iterations=1000000` so wall time is intended to bind first. Both retain validated incumbents on limit.
- Timing distinction: SciPy's HiGHS solver timer starts after Python startup, provider model generation/parsing and MILP construction. The C++ heuristic timer starts inside `scenario_aware_local_search` after process startup, CLI parsing and fixture generation. BusyBox records full-process elapsed/resource data separately. Equal internal limits therefore do not imply identical end-to-end timing boundaries.
- Oracle: complete finite-route oracle only at size 8 for each objective, requested in both adapters. It is the same oracle result, used as a correctness check, not a third timed algorithm or global route oracle. No exhaustive run above 8.
- Candidate freeze: every validated incumbent is written immediately to its own immutable-schema artifact, including limit outcomes. Search failure, timeout, infeasibility and provider failure remain distinct. Missing artifacts are retained as outcomes, never replaced.
- Candidate commitment: after all 16 train commands, record every artifact SHA-256 and embedded candidate/source identity before selecting any new holdout seed.
- Holdout: only after the candidate commitment, select one previously unrecorded uint64 seed from local OS randomness, record its selection/reveal, and replay every frozen candidate exactly once. Do not inspect holdout data, optimize holdout, alter objective/settings, replace artifacts or rerun a condition after reveal. Seed 303 remains explicitly reused validation from the earlier study and is not the new holdout.
- Outcome retention: raw stdout/stderr/BusyBox-time records, nonzero exits, candidate artifacts, environment, exact commands, source identities and all holdout feasible/infeasible outcomes remain in this run bundle. A timeout or operational failure is not infeasibility.

## Interpretation

SciPy reports incumbent, dual bound and gap. The constructive/local-search method has no valid global dual bound; its incumbent objective, local-optimum flag, counters and termination status are reported instead, with bound/gap explicitly unavailable. All optimality and infeasibility statements remain limited to supplied finite route candidates. No broad algorithm-superiority claim will be made from this one synthetic matrix.
