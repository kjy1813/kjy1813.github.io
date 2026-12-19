# R-04 AGX finite-route MILP scale preregistration

Recorded before the first solver invocation on 2026-12-18 at 10:06 KST.

## Question and scope

Characterize whether the existing SciPy/HiGHS finite-route MILP returns a C++-validated incumbent, bound, gap, and scoped status within 30 seconds as the deterministic `sized-v1` family grows through 4, 8, 16, 32, and 64 functions. Run nominal and robust objectives because ten bounded solves are practical within the available session. This is one serial descriptive matrix, not a repeated benchmark or an algorithm comparison.

The family is intentionally limited: four fixed logical nodes, 12 directed links, `F-1` chain edges, two allowed nodes per function, four endpoint candidates per edge, and exactly one compatible route vector per assignment. Results apply only to supplied finite endpoint-route candidates. `global_claim=false`; a solver or oracle infeasibility result must not be described as global topology infeasibility.

## Frozen settings

- Source: clean `51cb1da9cbb36baf2534d830a184da3407cf8654` on `sdv/EE-02-mapping-validator` at session start.
- Platform: AGX Orin, aarch64, Linux 6.8.12-1021-tegra, 12 online CPUs; no installs or system changes.
- Build: Release, GCC 13.3.0, workspace-local CMake 3.28.3 and Ninja 1.11.1, `/tmp/zonal-sdv-r04-scale-build`.
- Runtime: Python 3.12.3, NumPy 1.26.4, SciPy 1.11.4, `taskset -c 8-11`.
- Matrix order: nominal 4, 8, 16, 32, 64; then robust 4, 8, 16, 32, 64. No concurrent solver process.
- Source partition and seed: train, 101 for every condition.
- Objective controls: scenario weight 1, CPU weight 10, traffic weight 1, CPU scale 1,000,000 ppm, traffic scale 1,000,000 bytes/s.
- Solver controls: 30-second solver limit, requested relative MIP gap 0.0. GNU `time` independently records process wall elapsed, user/system CPU, maximum RSS, and command exit status.
- Oracle: `--compare-oracle` only for sizes 4 and 8. No exhaustive search above 8. The existing default one-million assignment and route caps exceed the complete 16 and 256 spaces.
- Candidate: each condition writes its own frozen artifact only if its train incumbent passes the unchanged C++ validator. There is no cross-size or cross-objective winner selection.
- Holdout commitment: SHA-256 `07726e9ed02657e8845450039234a154a5c29b58e34ac3e2c28efb0db10d05b4` over ASCII `holdout-seed-v1:<seed>`. The seed is kept out of this preregistration and will be recorded in `holdout-reveal.txt` only after all ten train commands and candidate freezes finish.
- Holdout rule: replay every successfully frozen artifact once against that same fixed separate holdout seed. Do not optimize holdout, inspect it before all freezes, tune settings, replace a candidate, or rerun after reveal.
- Outcome retention: keep stdout, stderr, GNU-time record, candidate artifact if produced, environment observations, command order, nonzero exits, and blocked cases. No opportunistic reruns. An operational interruption would create a separately identified failed attempt rather than overwrite a raw file.

## Exact command forms

From `common-platform/`, with `PROVIDER=/tmp/zonal-sdv-r04-scale-build/mapping_solver_bridge`, each matrix command is:

```sh
/usr/bin/time -f 'wall_seconds=%e\nuser_seconds=%U\nsystem_seconds=%S\nmax_rss_kib=%M\nvoluntary_context_switches=%w\ninvoluntary_context_switches=%c\nexit_status=%x' -o TIME \
  taskset -c 8-11 python3 tools/mapping_milp.py \
  --provider "$PROVIDER" --fixture sized --functions SIZE \
  --partition train --seed 101 --scenario-weight 1 --cpu-weight 10 \
  --traffic-weight 1 --cpu-scale-ppm 1000000 \
  --traffic-scale-bytes-per-second 1000000 --objective OBJECTIVE \
  --time-limit 30 --mip-rel-gap 0 --freeze-candidate CANDIDATE \
  [--compare-oracle]
```

After the holdout reveal, each existing candidate is replayed once with:

```sh
/usr/bin/time -f 'wall_seconds=%e\nuser_seconds=%U\nsystem_seconds=%S\nmax_rss_kib=%M\nexit_status=%x' -o TIME \
  taskset -c 8-11 python3 tools/mapping_holdout.py \
  --provider "$PROVIDER" --artifact CANDIDATE --holdout-seed REVEALED_SEED
```

## Interpretation rules

- Report SciPy status/message, `result_status`, process exit, solver objective, dual bound, gap, incumbent validation, wall time, and resource observations independently.
- Exit 1 from `mapping_milp.py` is an expected bounded non-proof outcome when exact candidate-scope optimality is not established, not an operational failure by itself.
- `optimal_within_candidate_routes` means only exactness within supplied finite routes after C++ revalidation and exact objective agreement.
- `infeasible` means candidate-scope infeasible only. `limit`, `unknown`, missing incumbent, and missing bounds remain exactly those states.
- Small-oracle agreement is a correctness comparison on this restricted family, not evidence of scalable exhaustive search.
- Timing is one sequential observation per condition under dynamic AGX conditions. It supports descriptive difficulty ratios only, not confidence, causality, a speedup, or a hard bound.
