# Session 20261218-100657-KST-SISYPHUS-JUNIOR-R04-SCALE — bounded AGX MILP scale

- Start / end (KST, UTC+09:00): 2026-12-18 10:06–10:28 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / NVIDIA Jetson AGX Orin / prior `ENV-20261211-224804-AGX-ORIN` plus run-local snapshots
- Task IDs / track: R-04 / EE-03 / P1
- Status: REVIEW
- Base commit / branch: `51cb1da9cbb36baf2534d830a184da3407cf8654` / `sdv/EE-02-mapping-validator`, clean at start
- Source changes: none; local evidence and tracking records only; NOT_SYNCED, no commit/PR/push requested
- Objective: execute one bounded serial nominal/robust F=4/8/16/32/64 matrix, compare complete 4/8 oracles, freeze validated train candidates, reveal and replay a separate fixed holdout, preserve all outcomes, and characterize feasibility/difficulty without global claims.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 10:06–10:09 | Read required project/research/evidence contracts; inspect solver, fixture, oracle, freeze/replay, tests and source state | complete | Settings and interpretation frozen in run preregistration before a solver invocation |
| 10:09 | Capture environment; configure/build Release with optional SciPy tests using workspace-local CMake/Ninja and command-scoped library path | build 0 | AGX/aarch64, MODE_50W, GCC 13.3.0, Python 3.12.3, NumPy 1.26.4, SciPy 1.11.4; build succeeded |
| 10:10–10:11 | Ten preregistered commands using `/usr/bin/time` | shell 127 before child | `/usr/bin/time` absent; empty stdout and error files retained; no solver started and no candidate created |
| 10:12–10:15 | Ten actual serial BusyBox-timed train solves, fixed registered order and settings | eight exit 0; two exit 1 | F=4–32 exact in candidate scope; both F=64 time-limited with validated incumbents and nonzero bounds/gaps; ten artifacts frozen |
| 10:15 | Reveal committed seed `303` after confirming ten artifacts | commitment matched | `holdout-reveal.txt`; no setting/candidate change |
| 10:16–10:18 | Ten serial `mapping_holdout.py` replays | all exit 0 | every unchanged candidate evaluated and feasible; identity/source/holdout checks passed |
| 10:18–10:28 | Post-run telemetry, model-dimension analysis, full CTest, archive integrity/privacy checks and evidence synthesis | CTest 29/29; archive checks pass | two telemetry samples, complete raw/compact evidence and limitations retained; 106 checksums and raw-to-summary assertions pass |

## Technical decisions and alternatives

- Ran both objectives because ten 30-second-bounded conditions fit the session and preserve the requested objective comparison. No algorithm or parameter tuning occurred.
- Used source seed 101 and committed holdout seed 303, matching the published workflow. Commitment is audit discipline, not statistical-independence or secrecy proof.
- Replaced unavailable `/usr/bin/time` only after preserving every failed launch. Already-installed BusyBox `time` supplied equivalent required process metrics; installing a package or changing system state was rejected.
- Classified exit 1 at F=64 as a valid bounded non-proof result because raw records contain C++-validated incumbents, bounds and gaps. It is neither operational failure nor infeasibility.

## Problems and failed attempts

- `/usr/bin/time` was absent, producing ten pre-child launch failures. Raw unprefixed condition files remain; actual records use `run-` prefixes.
- Initial CMake version query lacked extracted `librhash` in `LD_LIBRARY_PATH`; configure/build used the documented command-scoped path successfully.
- `jetson_clocks --show` required root and `tegrastats --count` was unsupported. No privilege/settings change was attempted; a bounded continuous tegrastats call captured two samples and was intentionally timeout-stopped.
- Initial dimension analysis lacked `PYTHONPATH=tools`; corrected invocation used the existing modules and emitted exact 32/64/128/256/512 variables and 98/138/218/378/698 rows.

## Verification

- Release configure/build: pass.
- Full optional-SciPy CTest: 29/29 pass in 29.45 seconds.
- Actual CLI surface: ten train solves and ten holdout replays manually executed; raw JSON parsed and agreed with compact results.
- Complete 4/8 finite oracles: four of four report complete candidate search and objective match.
- Holdout: ten of ten artifacts regenerated/revalidated source identity and evaluated feasible on seed 303.
- Privacy scan: raw personal workspace paths sanitized; no token, credential, serial, MAC or private endpoint retained.

## Results and limitations

At F=32, nominal and robust proved exact within supplied routes in 3.13 and 3.34 seconds. At F=64, both used the full 30-second solver budget and retained feasible incumbents at 0.7347% and 0.3863% gap. This establishes a practical bounded-difficulty transition for downstream investigation only on this synthetic four-node chain family.

No result proves global route optimality/infeasibility, holdout optimality, scalable asymptotics, statistical repeatability, architecture superiority, calibrated application performance, schedulability, hard real time, physical network behavior or GPU benefit. Dynamic clocks, one observation, no continuous thermal trace and no isolation prevent such claims.

## Handoff and sync

Evidence: [summary](../experiments/2026-12-18/RUN-20261218-100657-EE-R04-MILP-SCALE/summary.md), [manifest](../experiments/2026-12-18/RUN-20261218-100657-EE-R04-MILP-SCALE/manifest.json), [results](../experiments/2026-12-18/RUN-20261218-100657-EE-R04-MILP-SCALE/results.json).

Lead should verify archive hashes/raw-to-summary consistency, then use the 64-function bounded gap and observed resource growth to prioritize solver formulation, heuristic and GPU investigations. Status is local NOT_SYNCED by explicit user request; no commit or push was attempted.

## Provenance correction - 2026-12-18 11:32 KST

The 10:15 entry above accurately records this run's local freeze-then-reveal sequence, but its holdout interpretation is superseded. Seed 303 had already been selected and used at 07:52 KST in `20261218-073633-KST-SISYPHUS-JUNIOR-R01-R04-SIZED-FIXTURE.md`, before this scale session began. The ten unchanged replays are therefore previously exposed, reused validation evidence, not a fresh independent holdout or independent replication. No raw output, candidate, reveal record, result value, solver condition, or no-tuning observation was changed. The checksummed correction is linked from the run manifest and summary.
