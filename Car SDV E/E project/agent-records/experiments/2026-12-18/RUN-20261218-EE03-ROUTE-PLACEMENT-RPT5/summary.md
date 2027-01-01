# EE-03 AGX routing and placement evidence

## Scope and integrity

This bundle archives all 30 routing JSONL outputs and all five placement JSONL outputs byte-for-byte under `raw/`. The run executable reported source revision `8fd490b326cb912368848fe1048f8ccdc31af181`, clean, from build metadata. The routing reference is the verbatim `canonical_paths` source from `0d66168d8acc9e0388e8987b454da70905ad1b87`. Private executable and staging paths are not retained.

The runs used GCC 13.3.0 Release binaries and `taskset -c 8-11`. A read-only check before the runs reported `MODE_50W`. One tegrastats point around 00:53:13/14 KST reported CPU about 47.3-47.5 C, dynamic CPU frequencies including 729 and 1497 MHz, and other CPU activity. There was no continuous thermal instrumentation, fixed-clock proof, or host-isolation proof. No source process start timestamp was captured. The source-file mtime range in `config.json` is filesystem metadata only, not run start/end time.

## Routing correctness and observations

All 30 comparisons reported `routes_equivalent=true`, `comparison_complete=true`, `search_truncated=false`, and a `Complete` reference safety preflight. The preflight verified that the historical reference call was safe to run, but it was outside the timed original-reference region. Bounded BFS selected the same route; it did not enumerate the entire route space.

Each list below is R1 through R5 in retained order. Odd repetitions were reference-first and even repetitions BFS-first. Seeds are 1 through 5 within each fixture/middle-node condition. Values are observed single-call wall elapsed ns from `std::chrono::steady_clock`; no confidence interval or speedup claim is made from five samples.

| Fixture / middle nodes | Original reference elapsed ns, R1..R5 | Bounded BFS elapsed ns, R1..R5 | Materialized completed paths, reference / BFS |
|---|---|---|---|
| Sparse / 2 | 4,448; 4,481; 4,096; 3,936; 3,584 | 2,368; 2,336; 2,208; 2,336; 2,240 | 1 / 1 |
| Sparse / 4 | 4,256; 4,832; 4,608; 4,480; 4,673 | 2,880; 2,528; 2,656; 2,848; 2,688 | 1 / 1 |
| Sparse / 6 | 5,504; 5,184; 5,504; 5,568; 4,992 | 3,168; 3,200; 3,104; 3,168; 3,072 | 1 / 1 |
| Dense / 2 | 7,872; 4,896; 7,072; 4,960; 7,040 | 1,952; 3,840; 1,824; 3,968; 1,792 | 4 / 1 |
| Dense / 4 | 37,057; 37,249; 38,049; 37,473; 36,481 | 2,336; 1,952; 2,464; 2,144; 2,368 | 64 / 1 |
| Dense / 6 | 1,354,521; 1,489,275; 1,362,904; 1,308,888; 1,327,832 | 3,584; 2,592; 3,680; 3,136; 3,392 | 1,956 / 1 |

The direct result is narrow: selected routes were equivalent for these complete fixtures, while the dense reference materialized 4, 64, and 1,956 completed paths as middle nodes increased and BFS materialized one. `materialized_completed_path_count` is a count of retained completed `LinkPath` vectors. It is not bytes, RSS, vector capacity, allocator overhead, guard traversal, or total working storage. The elapsed samples are not a total mapping-algorithm before/after measurement.

## Placement elapsed observations

Every placement result was `CandidateFound` and `Feasible`. Each list is observed host elapsed ns for R1 through R5. Invocation order was fixed, not counterbalanced: distributed, domain, zonal; within each topology, manual, capacity-aware, communication-aware, exhaustive-oracle. These samples describe execution cost under that order and are not used to rank strategies.

| Topology / strategy | Observed host elapsed ns, R1..R5 |
|---|---|
| Distributed / manual | 122,914; 231,236; 151,683; 163,363; 115,458 |
| Distributed / capacity-aware | 133,026; 238,788; 290,438; 201,828; 127,298 |
| Distributed / communication-aware | 125,571; 225,348; 162,371; 188,228; 118,658 |
| Distributed / exhaustive-oracle | 967,761; 1,596,413; 1,257,526; 1,458,043; 950,801 |
| Domain / manual | 62,849; 103,649; 80,577; 90,690; 56,897 |
| Domain / capacity-aware | 122,691; 178,180; 152,162; 165,123; 109,538 |
| Domain / communication-aware | 116,354; 172,099; 145,698; 155,939; 106,594 |
| Domain / exhaustive-oracle | 876,175; 1,355,001; 1,118,196; 1,229,751; 811,823 |
| Zonal / manual | 61,250; 95,778; 77,442; 86,626; 58,881 |
| Zonal / capacity-aware | 116,514; 184,067; 146,978; 191,203; 109,762 |
| Zonal / communication-aware | 110,658; 168,579; 142,275; 153,731; 107,426 |
| Zonal / exhaustive-oracle | 915,216; 1,342,552; 1,163,893; 1,234,679; 890,768 |

Only the exhaustive-oracle results completed both assignment and routing spaces: 16 assignment and 16 route combinations per topology, with no path limit reached. Manual and greedy results are feasible candidates, not exhaustive or optimality evidence.

## Modeled placement comparison

The following are deterministic synthetic-model outputs, not AGX utilization measurements. All three topologies hold aggregate resources constant: five nodes, eight directed links, 4,000,000 CPU microcores, 1,000 modeled memory bytes, and 1,600,000 modeled directed-link bytes/s. The objective is lexicographic in CPU, memory, link, then routed traffic.

| Topology / strategy | Worst CPU ppm | Worst memory ppm | Worst link ppm | Aggregate routed traffic ppm |
|---|---:|---:|---:|---:|
| Distributed / manual, capacity-aware, communication-aware, oracle | 550,000 | 320,000 | 500,000 | 66,500 |
| Domain / manual or capacity-aware | 550,000 | 320,000 | 500,000 | 106,334 |
| Domain / communication-aware | 762,500 | 960,000 | 500,000 | 29,167 |
| Domain / exhaustive-oracle | 550,000 | 320,000 | 500,000 | 53,167 |
| Zonal / manual or capacity-aware | 550,000 | 320,000 | 500,000 | 66,500 |
| Zonal / communication-aware | 700,000 | 640,000 | 500,000 | 42,500 |
| Zonal / exhaustive-oracle | 550,000 | 320,000 | 500,000 | 53,167 |

Under the complete oracle and matched aggregate resources, domain and zonal have the same first three objective components as distributed and a lower modeled routed-traffic component, 53,167 versus 66,500 ppm. Their modeled routed-link traffic is 39,200/132,000/84,000 bytes/s for steady/perception-burst/logging-burst, versus distributed 45,600/138,400/135,200. Minimum modeled total-resource headroom is 680,000/450,000/550,000 ppm for all three oracle placements. Logging-burst minimum link headroom is 744,000 ppm for domain/zonal and 680,000 ppm for distributed.

The domain and zonal communication-aware candidates reduce modeled traffic further, but worsen earlier lexicographic CPU and memory components. This is a modeled trade-off, not architecture superiority. Full assignments, routes, objective components, search counts, and per-scenario CPU/memory/link headroom and traffic are retained in `analysis.json`.

## What was and was not measured

- Measured: single-call route reference, BFS, and safety-preflight wall elapsed ns; single-call placement strategy host elapsed ns.
- Generated by the synthetic model: placement CPU/memory/link utilization, aggregate and scenario traffic, capacities, objective components, and headroom.
- Algorithmic counts: completed paths, exploration steps, assignments, and route combinations. They are not hardware memory measurements.
- Not measured: bytes/RSS for routing, total mapping algorithm before/after under an identical implementation/objective, calibrated application cost, physical network behavior, schedulability, continuous thermal history, clock uncertainty, or hard-real-time behavior.
- Statistical scope: five sequential samples per condition are reported descriptively; there is no confidence, significance, causality, or generalized speedup claim.

## Reproduction

From this bundle, using only cached dependencies:

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py | cmp analysis.json -
uv run --offline verify_archive.py
sha256sum -c sha256sums.txt
```

`PASS` means the archived evidence, correctness fields, and deterministic analysis passed their checks. It does not mean an architecture or algorithm improvement was established.
