# EE-03 AGX full-mapping route-lookup comparison

## Scope and provenance

This bundle preserves 30 successful JSONL outputs byte-for-byte under `raw/` and the empty stdout from the preceding failed sparse n2 invocation under `failed/`. The executable emitted source revision `4b3e5791a8c47aecce6ba08aad0791f72b7d4a11-dirty`; it must not be described as clean. A later repository status showed only untracked `common-platform/tests/__pycache__/`, but no continuously captured status establishes the exact build-time dirty diff, so the dirty scope remains unknown.

The Release binary used GCC 13.3.0 and `taskset -c 8-11`. Runs began approximately 60 seconds after build. There was no continuously monitored thermal or CPU-frequency record, no fixed-clock proof, no measured clock uncertainty, and no isolation proof. A prior `MODE_50W` observation was not captured at the run timestamp and is not attributed to these runs. Process start timestamps and source-file mtimes are not retained.

The only changed algorithmic variable was the route lookup inside the same communication-aware greedy mapping path: guarded historical `canonical_paths` from `0d66168d8acc9e0388e8987b454da70905ad1b87` versus bounded BFS. Placement order, constraints, tie handling, validation, evaluation, and the existing lexicographic objective remained shared.

## Failed attempt

The first sparse n2 repetition exited 2 because `mapping_greedy_compare` accepts `--middle-nodes` only in `[4,8]`. Its stdout file is retained byte-empty. The lead observed stderr, but no stderr artifact or exact stderr text is available, so none is reconstructed. This attempt is excluded from the 30 successful comparison count.

## Status and equivalence

All 30 successful pairs reported reference guard `Complete`; both methods reported `Completed`, `CandidateFound`, and `Feasible`; `comparison_complete=true`; and `search_truncated=false`. Each emitted equivalence field was true in 30/30 records: candidate status/result, assignments, routes, validation/feasibility, objective, and detailed metrics. Assignment plus route agreement therefore held for the complete mapping in 30/30 retained records.

The archive labels these records `CAPPED_MATCH`, not equality. This means only that the complete guard and comparison finished under the retained caps and all emitted equivalence fields matched for these fixtures. It is not a proof of equivalence outside sparse/dense n4/n5/n6, seeds 1-5, or the configured caps.

## Exact paired timing observations

Each list is R1 through R5. Odd repetitions were reference-first and even repetitions BFS-first. Values are raw single-call `std::chrono::steady_clock` nanoseconds. `R-B` is the paired formula `original_reference - bounded_bfs`; it is descriptive and is not called a speedup.

### Full mapping wall time

| Fixture / middle nodes | Reference R1..R5 | BFS R1..R5 | Paired R-B R1..R5 |
|---|---|---|---|
| Sparse / 4 | 255716; 91777; 274435; 87393; 151554 | 168674; 140930; 89505; 135426; 92449 | 87042; -49153; 184930; -48033; 59105 |
| Sparse / 5 | 173090; 112705; 185314; 127042; 141282 | 112802; 156098; 104194; 190915; 93601 | 60288; -43393; 81120; -63873; 47681 |
| Sparse / 6 | 242979; 110881; 149122; 107938; 142530 | 170371; 153026; 104417; 140834; 106401 | 72608; -42145; 44705; -32896; 36129 |
| Dense / 4 | 273572; 237603; 273444; 244611; 275523 | 101537; 131393; 103425; 136066; 99969 | 172035; 106210; 170019; 108545; 175554 |
| Dense / 5 | 922316; 884779; 930220; 889131; 944268 | 119745; 159714; 118082; 164226; 118017 | 802571; 725065; 812138; 724905; 826251 |
| Dense / 6 | 5118978; 5019617; 5057026; 5014497; 5094273 | 146530; 197987; 147234; 203619; 144610 | 4972448; 4821630; 4909792; 4810878; 4949663 |

### Accumulated route lookup time inside mapping

| Fixture / middle nodes | Reference R1..R5 | BFS R1..R5 | Paired R-B R1..R5 |
|---|---|---|---|
| Sparse / 4 | 28897; 16736; 102785; 15265; 16480 | 21473; 10656; 10848; 10496; 12032 | 7424; 6080; 91937; 4769; 4448 |
| Sparse / 5 | 19616; 18593; 17184; 21248; 17984 | 15040; 14049; 12992; 14849; 12288 | 4576; 4544; 4192; 6399; 5696 |
| Sparse / 6 | 28576; 18528; 17952; 17600; 17472 | 22336; 13793; 13505; 13312; 14688 | 6240; 4735; 4447; 4288; 2784 |
| Dense / 4 | 144065; 143554; 147200; 148321; 147682 | 8000; 7744; 7712; 8160; 8320 | 136065; 135810; 139488; 140161; 139362 |
| Dense / 5 | 772970; 766218; 776426; 768426; 793482 | 9088; 8640; 9440; 9024; 9281 | 763882; 757578; 766986; 759402; 784201 |
| Dense / 6 | 4874303; 4819902; 4814751; 4817246; 4896543 | 10816; 10785; 10688; 10273; 11136 | 4863487; 4809117; 4804063; 4806973; 4885407 |

### Shared validator/evaluator boundary inside mapping

| Fixture / middle nodes | Reference R1..R5 | BFS R1..R5 | Paired R-B R1..R5 |
|---|---|---|---|
| Sparse / 4 | 106082; 35680; 64513; 34336; 61857 | 69505; 58305; 38208; 56897; 38656 | 36577; -22625; 26305; -22561; 23201 |
| Sparse / 5 | 67681; 45248; 94305; 50305; 57537 | 46849; 64321; 42977; 91393; 38368 | 20832; -19073; 51328; -41088; 19169 |
| Sparse / 6 | 103105; 43713; 63201; 43745; 60929 | 69441; 65664; 43744; 61921; 43648 | 33664; -21951; 19457; -18176; 17281 |
| Dense / 4 | 65569; 50176; 64353; 51425; 64769 | 47809; 62369; 49664; 62689; 46656 | 17760; -12193; 14689; -11264; 18113 |
| Dense / 5 | 75009; 64481; 75617; 65281; 75393 | 55264; 76385; 53665; 77953; 53280 | 19745; -11904; 21952; -12672; 22113 |
| Dense / 6 | 138082; 132898; 142978; 131042; 94145 | 67969; 93089; 67937; 93377; 65569 | 70113; 39809; 75041; 37665; 28576 |

Routing and validator/evaluator timings are instrumented portions within full mapping wall time; they are not independent additive totals. Exact minima, medians, maxima, objective vectors, graph sizes, statuses, equivalence arrays, guard counts, and all samples are in `analysis.json`.

## Reference guard and materialized paths

The all-ordered-pairs safety preflight ran before any historical route generation and outside the timed reference mapping call.

| Fixture / middle nodes | Guard elapsed ns R1..R5 | Reference / BFS materialized completed paths per run |
|---|---|---|
| Sparse / 4 | 253123; 118977; 229987; 119105; 126369 | 12 / 12 |
| Sparse / 5 | 358501; 213763; 200547; 266339; 192514 | 12 / 12 |
| Sparse / 6 | 537447; 319045; 390277; 313572; 309860 | 12 / 12 |
| Dense / 4 | 402565; 405926; 402245; 825611; 406502 | 288 / 12 |
| Dense / 5 | 2679683; 2635682; 2742787; 2712996; 2634754 | 1300 / 12 |
| Dense / 6 | 20945135; 20818765; 20629194; 21718648; 22949737 | 7172 / 12 |

`materialized_completed_path_count` counts completed `LinkPath` vectors retained across the 12 mapping route lookups. It is not bytes, allocator activity, vector capacity, total working storage, or process RSS. Historical path-exploration steps are unavailable and remain null in the raw records.

## Formulas and coverage limits

- Paired difference: `reference_ns - bfs_ns` for the same fixture, size, seed, and repetition.
- Reported median: `numpy.median` over five retained integer samples, serialized as an integer.
- Mapping agreement: emitted assignment agreement AND emitted route agreement.
- `CAPPED_MATCH`: guard complete AND comparison complete AND not truncated AND all six emitted equivalence fields true.
- Search caps: 100,000 reference paths, 50,000,000 guard steps, and 50,000,000 BFS steps.
- Coverage: two synthetic fixtures, three supported sizes, and five deterministically alternated repetitions per condition.

Five observations per condition and deterministic alternating order do not establish confidence, significance, causal attribution, or a generalized speedup. No claim is made for other graphs, sizes, seeds, caps, objectives, placement algorithms, thermal/frequency states, or isolated-system conditions. No physical-network, schedulability, hard-real-time, memory-byte/RSS, or architecture-superiority result follows from this bundle.

## Offline verification

From this bundle with the dependency already cached:

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```

Passing these checks establishes archive integrity and deterministic analysis, not an improvement claim.
