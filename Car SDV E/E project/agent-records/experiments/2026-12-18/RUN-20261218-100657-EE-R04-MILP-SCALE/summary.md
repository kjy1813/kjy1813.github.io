# R-04 AGX bounded finite-route MILP scale matrix

## Outcome

One serial, preregistered nominal-and-robust matrix was executed on AGX Orin for 4, 8, 16, 32, and 64 functions. Sizes 4 through 32 reached exact status within the supplied finite endpoint-route candidates with a C++-validated incumbent, equal incumbent/bound, and zero gap. Both 64-function runs reached the 30-second solver limit with a retained C++-validated incumbent and nonzero bound: nominal gap 0.7347% and robust gap 0.3863%. These are bounded feasible results, not exact optimality and not global claims.

The ten frozen train candidates were created before this run's commitment reveal, and all ten unchanged candidates were then evaluated once on seed 303 and remained feasible. However, seed 303 had already been exposed and used in the 07:52 KST sized-fixture session before this scale study began. These records are therefore previously exposed, reused validation replays, not fresh independent holdout evidence. They do not prove statistical independence, independent replication, or holdout optimality. No candidate replacement, rerun, or post-reveal tuning occurred within this scale study. See `provenance-correction.md`.

## Per-condition evidence

| Objective | Functions | Variables / rows | Result / exit | Incumbent | Objective / dual bound | Gap | Wall s | Max RSS KiB | Oracle | Reused validation |
|---|---:|---:|---|---|---:|---:|---:|---:|---|---|
| nominal | 4 | 32 / 98 | exact-in-candidates / 0 | validated | 666,872 / 666,872 | 0 | 0.61 | 245,808 | complete 16/16, match | evaluated feasible |
| nominal | 8 | 64 / 138 | exact-in-candidates / 0 | validated | 1,240,963 / 1,240,963 | 0 | 0.67 | 248,528 | complete 256/256, match | evaluated feasible |
| nominal | 16 | 128 / 218 | exact-in-candidates / 0 | validated | 2,472,066 / 2,472,066 | 0 | 0.72 | 252,688 | not run by design | evaluated feasible |
| nominal | 32 | 256 / 378 | exact-in-candidates / 0 | validated | 4,865,240 / 4,865,240 | 0 | 3.13 | 285,584 | not run by design | evaluated feasible |
| nominal | 64 | 512 / 698 | limit / 1 | validated | 9,593,318 / 9,522,834 | 0.007347 | 30.64 | 364,880 | not run by design | evaluated feasible |
| robust | 4 | 32 / 98 | exact-in-candidates / 0 | validated | 728,257 / 728,257 | 0 | 0.56 | 245,152 | complete 16/16, match | evaluated feasible |
| robust | 8 | 64 / 138 | exact-in-candidates / 0 | validated | 1,404,303 / 1,404,303 | 0 | 0.63 | 249,056 | complete 256/256, match | evaluated feasible |
| robust | 16 | 128 / 218 | exact-in-candidates / 0 | validated | 2,731,272 / 2,731,272 | 0 | 0.59 | 250,144 | not run by design | evaluated feasible |
| robust | 32 | 256 / 378 | exact-in-candidates / 0 | validated | 5,404,231 / 5,404,231 | 0 | 3.34 | 285,760 | not run by design | evaluated feasible |
| robust | 64 | 512 / 698 | limit / 1 | validated | 10,619,933.999999983 / 10,578,914 | 0.003863 | 30.63 | 461,040 | not run by design | evaluated feasible |

`exact-in-candidates` abbreviates the raw `optimal_within_candidate_routes` status only in this table. The raw JSON retains the complete status/message and `global_claim=false`. The 64-function process exit 1 is the CLI's registered non-proof outcome, not a missing result or operational crash.

## Small oracle comparison

Both objectives at 4 functions completed 16 assignment and 16 route combinations. Both objectives at 8 completed 256 and 256. All four oracle records report `optimal_within_candidates`, complete search, and exact objective agreement with the SciPy solution. No exhaustive oracle was invoked above 8.

## Difficulty and resource observations

For this implementation, the model has `8F` variables and `10F+58` dense constraint rows. From 4 to 64 functions, variables increased 16x, rows 7.12x, and dense matrix coefficient count increased from 3,136 to 357,376, or 113.96x. This coefficient count is structural, not measured allocated bytes.

Relative to size 4, observed nominal wall time ratios were 1.00, 1.10, 1.18, 5.13, and 50.23; robust ratios were 1.00, 1.13, 1.05, 5.96, and 54.70. Size-64 maximum RSS was 1.48x nominal and 1.88x robust relative to size 4. The useful transition in this single matrix is between 32, which proved exact in about 3.1–3.3 seconds, and 64, which retained feasible incumbents but exhausted 30 seconds. This does not isolate whether branch-and-bound, dense model construction, process startup, or another component dominates, and one observation per condition supports no confidence or asymptotic claim.

## Environment and controls

- Source commit: `51cb1da9cbb36baf2534d830a184da3407cf8654`, clean at start; no source-code changes, install, system change, power change, or clock change.
- Platform: NVIDIA Jetson AGX Orin, aarch64, Linux 6.8.12-1021-tegra, 12 online CPUs, MODE_50W.
- Toolchain: GCC 13.3.0, workspace-local CMake 3.28.3 and Ninja 1.11.1; Python 3.12.3, NumPy 1.26.4, SciPy 1.11.4.
- Runtime: serial order from `config.json`, `taskset -c 8-11`, 30-second solver limit, requested relative gap 0.0, train seed 101, fixed weights/scales.
- Post-run telemetry point: CPU temperatures about 46.6–46.7 C, dynamic CPU frequencies at 729/1497 MHz, GR3D 0%. There was no continuous thermal/frequency trace, fixed-clock proof, host isolation, or clock-uncertainty measurement.
- `jetson_clocks --show` was read-only but unavailable to this unprivileged process. No privilege or settings were changed.

## Preserved failures and protocol deviations

The preregistered command named `/usr/bin/time`, which is absent on this AGX. Ten initial commands therefore failed at shell launch before Python or the solver started; their empty stdout and stderr are preserved under the raw unprefixed condition names. The actual one-shot matrix uses the already-installed BusyBox `time` with `run-` prefixes, preserving wall/user/system time, maximum RSS, context-switch counts, and child exit status. No package was installed and no failed file was overwritten.

The first environment capture invoked workspace-local CMake without its command-scoped `LD_LIBRARY_PATH`, so that version query failed, while configure/build with the documented scoped library path succeeded. The attempted `tegrastats --count 1` option was unsupported; the failure remains in the environment record. A later bounded `timeout 3s tegrastats --interval 1000` captured two post-run samples; timeout exit 124 intentionally stopped the continuous collector. An initial model-dimension analysis command lacked `PYTHONPATH=tools` and failed before being rerun correctly. None of these preparation/analysis failures altered a solver condition or holdout decision.

## Limits

This `sized-v1` family is unusually regular: four fixed nodes, 12 directed links, one function chain, two allowed nodes per function, and exactly one compatible direct-or-colocated route vector per endpoint assignment. Scaling increases functions and chain edges but not node/topology diversity or route alternatives. It is synthetic modeled workload evidence, not calibrated AGX application execution or physical network behavior.

Every exact, bound, infeasible, or oracle statement is restricted to supplied finite endpoint routes. No global routing-space optimality or infeasibility, architecture superiority, schedulability, hard-real-time, GPU acceleration, statistical repeatability, or generalized performance result follows. The matrix is intended to establish a reproducible baseline and identify that 64 functions is bounded-but-unproven under this 30-second setting for downstream algorithm and GPU work.

## Reproduction and raw evidence

The immutable design is in `preregistration.md` and `config.json`; `holdout-reveal.txt` preserves the run-local post-freeze reveal even though seed 303 was already exposed earlier. `results.json` is a compact historical transcription. Raw solver, oracle, validator, replay, timing, environment, build, test, and failed-launch records are under `raw/`; exact frozen vectors and identities are under `candidates/`. The additive interpretation correction is `provenance-correction.md`. Artifact SHA-256 values, prior integrity anchors and sizes are listed in `manifest.json` and `sha256sums.txt`.

The optional-SciPy Release build and full CTest suite passed 29/29 after the matrix. Manual surface QA consisted of the actual ten train CLI executions and ten separate unchanged validation replays using the previously exposed seed 303; separate invocations do not establish statistical independence. All emitted parseable records with the statuses shown above.
