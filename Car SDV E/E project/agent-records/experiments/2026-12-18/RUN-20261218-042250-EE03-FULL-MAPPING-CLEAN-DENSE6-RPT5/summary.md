# EE-03 clean-source dense6 full-mapping reproduction

## Scope and provenance

This bundle preserves five successful dense-six-middle-node JSONL outputs byte-for-byte under `raw/`. The Release executable emitted source revision `610c0666a868e430238d416190710a07d0cc2acf` without a `-dirty` suffix. This establishes a clean source tree when build-time provenance was generated; it does not assert that the worktree remained clean later. The source was a fresh detached worktree at that commit. The retained executable SHA-256 was `244d69a1a4af79db72ce18a4848b0ca363d4e7c874e7dd8ffe397bc99ee2fa5d` (374,696 bytes).

The build evidence records Release (`-O3 -DNDEBUG`), GNU C++ 13.3.0, CMake 3.28.3, Ninja 1.11.1, aarch64, and `BUILD_TESTING=ON`. Exact configure/build argv were not retained and are not reconstructed. Runs began approximately 60 seconds after build and used `taskset -c 8-11`.

At 2026-12-18 04:22:50 KST, immediately before the sequential runs, `nvpmodel` reported `MODE_50W`; uptime reported load averages 1.67/1.90/1.84 and two logged-in users. There was no continuous thermal/frequency telemetry, fixed-clock proof, host-isolation proof, or measured clock uncertainty. Process start timestamps are unavailable.

The only changed algorithmic variable was route lookup inside the same communication-aware greedy mapper: guarded historical `canonical_paths` from `0d66168d8acc9e0388e8987b454da70905ad1b87` versus bounded BFS. Placement, constraints, tie handling, final routing construction, validation, evaluation, and the existing lexicographic objective were shared.

## Status and equivalence

All five pairs reported reference guard `Complete`; both methods reported `Completed`, `CandidateFound`, and `Feasible`; `comparison_complete=true`; and `search_truncated=false`. Candidate, assignment, route, validation, objective, and detailed-metric equivalence were true in 5/5 records. The archive labels each result `CAPPED_MATCH`, which is observed agreement for this fixture, seeds, and caps, not general algorithmic equality.

All runs mapped `ingress -> source`, `stage-a -> middle-0`, `stage-b -> middle-2`, and `output -> sink`. Both methods selected identical routes within every repetition. The seed-dependent `ingress-to-output` route used middle-1, middle-3, middle-0, middle-0, and middle-2 for R1 through R5. The objective vector was identical between methods per run: CPU 100000 ppm, memory 100000 ppm, aggregate routed traffic 1829 ppm, and worst-link 12800/12800/25600/25600/25600 ppm.

## Per-run measured outputs

Values are single-call `std::chrono::steady_clock` nanoseconds. Odd repetitions were reference-first and even repetitions BFS-first. `R-B` is the descriptive paired difference `original_reference - bounded_bfs`, not a speedup.

| Run / order | Mapping reference / BFS / R-B | Routing reference / BFS / R-B | Validator-evaluator reference / BFS / R-B | Validation |
|---|---:|---:|---:|---|
| R1 / reference-first | 5603831 / 160068 / 5443763 | 5314546 / 11680 / 5302866 | 161091 / 73506 / 87585 | Feasible / Feasible |
| R2 / bfs-first | 4999114 / 215268 / 4783846 | 4785061 / 11072 / 4773989 | 144131 / 94818 / 49313 | Feasible / Feasible |
| R3 / reference-first | 5121165 / 146979 / 4974186 | 4870087 / 11073 / 4859014 | 144515 / 67713 / 76802 | Feasible / Feasible |
| R4 / bfs-first | 5031339 / 208996 / 4822343 | 4820391 / 10624 / 4809767 | 141475 / 96098 / 45377 | Feasible / Feasible |
| R5 / reference-first | 5098573 / 145571 / 4953002 | 4896007 / 10912 / 4885095 | 99171 / 66210 / 32961 | Feasible / Feasible |
| Median | 5098573 / 160068 / 4953002 | 4870087 / 11072 / 4859014 | 144131 / 73506 / 49313 | Feasible / Feasible |

Routing and validator/evaluator timings are instrumented portions within mapping wall time and are not independent additive totals. `analysis.json` retains both methods' full assignments, routes, objectives, statuses, timing fields, path fields, guards, graph sizes, limits, and equivalence fields for every run.

## Guard and path observations

Reference guard elapsed values were 29887965, 21084993, 20927166, 21478410, and 21151938 ns. Every guard checked 64 ordered node pairs, explored 1,802,388 steps, and completed 7,826 paths. The preflight was outside the timed reference mapping call.

The historical method materialized 7,172 completed paths per run; BFS materialized 12 and explored 341, 343, 333, 330, and 330 steps. Neither search reported its exploration limit reached. These are algorithmic counts of retained completed `LinkPath` vectors, not bytes, allocations, vector capacity, total working storage, or process RSS. RSS was not measured.

## Qualified comparison with original dirty archive

The original archive `RUN-20261218-EE03-FULL-MAPPING-RPT5` remains unchanged. Its dense6 source revision was `4b3e5791a8c47aecce6ba08aad0791f72b7d4a11-dirty`, with unknown build-time dirty scope. Median nanoseconds are shown only for traceability:

| Boundary | Clean reference / BFS | Original dirty reference / BFS |
|---|---:|---:|
| Mapping wall | 5098573 / 160068 | 5057026 / 147234 |
| Routing | 4870087 / 11072 | 4819902 / 10785 |
| Validator-evaluator | 144131 / 73506 | 132898 / 67969 |

These are separate sequential five-run observations with different build provenance and no continuous thermal/frequency telemetry, fixed-clock proof, host isolation, or measured clock uncertainty. The table supports no causal attribution, confidence statement, generalized performance claim, or speedup claim.

## Offline verification

From this bundle, without network access or third-party dependencies:

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```

Passing these checks establishes raw-byte preservation, deterministic analysis, archive integrity, and sanitization. It does not establish general performance, memory/RSS reduction, physical-network behavior, schedulability, hard-real-time behavior, or architecture superiority.
