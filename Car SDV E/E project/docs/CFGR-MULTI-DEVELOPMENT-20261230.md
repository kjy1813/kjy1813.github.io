# CFGR multi-reallocation development record

Status: `PUBLIC SANITIZED`, negative/descriptive development result, 2026-12-30.
This record compares the actual from-input CFGR multi path with the frozen Local,
`four_incremental`, and ordinary multi baselines. It is not a holdout result, a
release benchmark, a novelty claim, or a claim of independent production
validation.

## Research question and scope

The question was whether conflict-guided ordering, with optional structural
route guidance and incremental objective evaluation, changes the feasible
solution or objective relative to the existing methods when every arm starts
from the same generated input.

The study used four distinct input cells (two public size labels, each crossed
with two anonymized fresh-seed cells), five fixed repeats per cell, and eight
arms: 160 rows in total. The partition was train-only. No holdout input was
read or tuned against. Seed values, private paths, raw records, and machine
identifiers are intentionally omitted here.

## Implementation actually tested

The original one-function CFGR prototype remains preserved as a separate
functional artifact. This study tested the from-input multi-reallocation path,
not a renamed version of that prototype. Winning/final graph JSON telemetry was
added after the P07 runs; those runs do not measure the cost of that later
instrumentation.

The multi path:

1. Constructs the generated input internally and starts the search from that
   input's initial assignment.
2. Uses validation feedback and/or structural route incidence to order function
   groups and allowed node alternatives. The ablations remove one guidance
   source at a time.
3. Enumerates compatible route combinations for each assignment candidate and
   sends each visited candidate through the existing full mapping/objective
   path. It does not accept a candidate solely because a ranking signal favors
   it.
4. Retains a feasible candidate only when the existing candidate path reports
   it feasible and its exact rational objective improves the incumbent.
5. Returns explicit search-limit status rather than treating a capped search as
   complete.

The registered caps were the following:

| cap or setting | value |
|---|---:|
| mapped candidate cap, every arm | 1,000,000 |
| algorithm wall cap | 2,000 ms |
| bridge end-to-end cap | 2,000 ms |
| external process cap | 5.0 s |
| ordinary exact-three/four caps | 10,000 each |
| CFGR function-group cap | 1,000,000 |
| CFGR assignment-candidate cap | 1,000,000 |
| CFGR route-candidate-evaluation cap | 1,000,000 |
| CFGR maximum group size | 4 |

These are search and accounting caps, not equal CPU-work budgets. In particular,
the mapped-candidate equality does not prove equal total validation work because
candidate construction also performs model-level validation that was not
counted by the harness.

## Correctness checks and evidence boundary

A separate small brute-force oracle was retained and verified on a finite
fixture with 12 placement/route combinations. It independently enumerates the
finite assignment and route choices and calculates that fixture's constraints
and exact objective without invoking the production candidate validator. This is a
correctness check for that small fixture and finite enumeration; it is not a
proof of global optimality for the 160-row development campaign.

The campaign also had a post-hoc read-only revalidation of all 160 returned
candidates using the frozen production bridge's `--validate-candidate` mode:
160/160 reproduced feasible status, objective fields, and candidate identity.
That process is independent in execution and output mapping, but it calls the
same production validation implementation. It must therefore not be described
as a mathematically independent validator.

## Campaign integrity and terminal statuses

All 160 expected rows were present, attempted, started, and parseable. There
were no launch errors, external timeouts, unsupported rows, or incomparable
budgets. All 160 rows returned a feasible candidate. The harness quality label
was `validated_candidate` for 140 rows and `not_validated` for 20 rows because
those 20 rows ended with an explicit search limit:

| terminal result | rows | interpretation |
|---|---:|---|
| `candidate_found`, exit 0 | 140 | feasible candidate found before the recorded limit result |
| `search_limit_reached`, exit 1 | 20 | feasible candidate returned, but the harness does not label it validated |
| external timeout | 0 | no timeout censoring |
| launch error | 0 | P06 is kept separate; see below |

The four CFGR incremental arms each had 15 `candidate_found` and 5
`search_limit_reached` rows. The combined CFGR full arm had 20 `candidate_found`
rows. Local, `four_incremental`, and ordinary multi each had 20
`candidate_found` rows.

## Matched objective result

Objectives are exact rational values and lower is better. Each pair uses the
same anonymized input cell and repeat. Across all 20 paired repeats, Local had
the lower objective in zero cases against every non-Local arm. Each of the
following arms had the lower objective against Local in all 20 cases:

| comparison | lower-objective wins | ties |
|---|---:|---:|
| Local vs `four_incremental` | `four_incremental` 20 | 0 |
| Local vs ordinary multi | ordinary multi 20 | 0 |
| Local vs each CFGR variant | CFGR variant 20 | 0 |

`four_incremental`, ordinary multi, all four CFGR incremental ablations, and
CFGR combined full were exact ties in all 20 matched rows. Thus the observed
objective ordering is:

```text
Local has a higher (worse) objective;
four_incremental = ordinary_multi
  = CFGR combined/off/structural/validation-only incremental = CFGR combined full
```

The result gives no evidence that the
graph/route guidance, its ablations, or incremental evaluation improved the
solution objective on these inputs.

## Per-input-cell summary

The four cells below are anonymized to avoid publishing seed values. Each cell
contains five fixed matched repeats per arm. The exact paired result is uniform
over the 20 rows; status counts below are intentionally reported only at the
campaign level where the source analysis provides them.

| input cell | size label | repeats per arm | feasible rows per arm | objective relation |
|---|---:|---:|---:|---|
| A | 8 | 5 | 5/5 | Local loses every matched non-Local row; non-Local arms tie |
| B | 8 | 5 | 5/5 | Local loses every matched non-Local row; non-Local arms tie |
| C | 16 | 5 | 5/5 | Local loses every matched non-Local row; non-Local arms tie |
| D | 16 | 5 | 5/5 | Local loses every matched non-Local row; non-Local arms tie |

The source summary does not publish a per-cell split of the 5 CFGR incremental
search-limit rows, so this record does not invent one. Their pooled count is
reported above.

## Timing and candidate-count context

The following medians are pooled descriptive summaries over the four distinct
input cells, not a claim that one arm is faster on every input. Elapsed time is
outer process elapsed, including setup and teardown. Mapped dispatch is the
registered mapped-candidate counter. The pooled distributions mix the two size
labels, so they are not a controlled performance comparison and no speedup is
claimed.

| arm | mapped dispatch p50 | elapsed p50 (ms) | status note |
|---|---:|---:|---|
| Local | 36 | 15.357 | 20/20 candidate found |
| `four_incremental` | 1,946 | 403.094 | 20/20 candidate found |
| ordinary multi | 2,562 | 453.203 | 20/20 candidate found |
| CFGR combined incremental | 2,680 | 544.894 | 15 found, 5 limit |
| CFGR off incremental | 2,680 | 544.547 | 15 found, 5 limit |
| CFGR structural incremental | 2,680 | 543.973 | 15 found, 5 limit |
| CFGR validation-only incremental | 2,680 | 544.920 | 15 found, 5 limit |
| CFGR combined full | 2,680 | 496.419 | 20/20 candidate found |

The timing and dispatch columns are context only. They do not establish a
runtime ranking because total validation work was not measured equally and the
pooled input sizes are confounded. No p95/p99, significance, generalization,
or real-time claim is made here.

## Ablation interpretation

The tested ablations were:

- `cfgr_combined_incremental`: validation plus structural guidance with the
  incremental objective path.
- `cfgr_off_incremental`: guidance disabled.
- `cfgr_structural_incremental`: structural guidance only.
- `cfgr_validation_only_incremental`: validation guidance only.
- `cfgr_combined_full`: combined guidance with incremental objective disabled.

All five CFGR variants produced the same exact objective fractions as
`four_incremental` and ordinary multi on every matched repeat. The incremental
variants also shared the same pooled limit count. This is a negative ablation
result: neither guidance source nor the incremental objective path demonstrated
a solution-quality advantage in this campaign.

## Relationship to P06 and prior records

P06's 160 pre-spawn `launch_error` records remain preserved and are not pooled
with P07. P07 is a distinct campaign with a new generated-input set and no
retry or continuation of P06. The original single-function prototype remains
the functional evidence record in `CFGR-PROTOTYPE-20261230.md`; this document
does not rewrite that result as a multi-search result. R08 calibration and its
SDV metrics are unrelated and are not used here.

No external chronology, timestamp authentication, or public reproducibility of
private raw data is claimed. The public evidence is this sanitized summary and
the existing public prototype/prior-art notes; raw manifests and row records
remain private.

## Prior-art boundary and novelty review

The four sources below are technique-specific comparisons, not an originality
search. Graph-guided ordering, bounded multi-move exploration, and incremental
objective evaluation each have established neighboring prior art. Their
combination in this EE fixture is therefore an unproven contribution, not a
novelty claim.

| source | technique in the source | CFGR distinction in this record | claim boundary |
|---|---|---|---|
| Dechter (1990), *Enhancement schemes for constraint processing: Backjumping, learning, and cutset decomposition* ([DOI](https://doi.org/10.1016/0004-3702(90)90046-3)) | Constraint-graph structure, conflict information, and search control | CFGR uses route-incidence/validation feedback to order function groups and node alternatives in a bounded multi-reallocation search; this is an application-specific ordering choice, not a new graph-search primitive. | Graph-guided ordering is established; no CFGR novelty or superiority is claimed. |
| Shaw (1998), *Using Constraint Programming and Local Search Methods to Solve Vehicle Routing Problems* ([DOI](https://doi.org/10.1007/3-540-49481-2_30)) | Constraint programming combined with local search and route neighborhoods | CFGR enumerates compatible route combinations for a bounded set of multi-function assignment candidates and still evaluates each candidate through the full mapping/objective path. | Bounded multi-move and route-neighborhood exploration are established families; this implementation is not claimed novel by itself. |
| Mladenovic & Hansen (1997), *Variable neighborhood search* ([DOI](https://doi.org/10.1016/S0305-0548(97)00031-2)) | Systematic changes among neighborhoods to escape or improve local solutions | CFGR's multi-function reassignment and candidate ordering are a problem-specific neighborhood schedule, with explicit caps rather than a general VNS contribution. | Multi-neighborhood search and neighborhood ordering are established; no independent VNS contribution is claimed. |
| Pacino & Jensen (2012), *Constraint-based local search for container stowage slot planning* ([DTU record](https://orbit.dtu.dk/en/publications/constraint-based-local-search-for-container-stowage-slot-planning/) and [author manuscript](https://backend.orbit.dtu.dk/ws/portalfiles/portal/54505244/Constraint_based_local_search_for_container_stowage_slot_planning.pdf)) | Constraint-violation guidance and incremental/delta objective evaluation | CFGR likewise uses violation feedback and an incremental objective path, but combines them with route-incidence ordering for this fixture and validates returned candidates through the existing full path. | Violation guidance and incremental evaluation are established; the CFGR combination remains unproven and is not a novelty claim. |

P07 provides no positive originality evidence: under the registered matched
candidate budget, the graph/structural-guidance ablation tied on the exact
objective with the non-graph variants on all 20 matched repeats. The campaign
is a train-only case study, not a holdout evaluation, so this negative result
does not establish general non-improvement either.

The appropriate conclusion is therefore negative: this development campaign
did not show a CFGR objective improvement, did not establish a fair equal-work
runtime advantage, and does not provide evidence for a novel algorithmic
contribution. The result supports retaining the small oracle and the original
prototype as bounded engineering evidence, while treating multi-CFGR adoption
as unsupported by this campaign.

## Evidence provenance and limitations

- Private source evidence: frozen P07 preregistration, read-only P07 analysis,
  matched-row summary, and post-hoc candidate-validation audit. Exact private
  paths and seed values are intentionally excluded from this public record.
- The 160-row analysis was post hoc and did not rerun the workload.
- Five repeats per cell are descriptive; no statistical inference is made.
- All returned candidates were feasible, but 20 search-limit rows are not
  harness-labeled validated candidates.
- The post-hoc validator reuses the frozen production implementation, so it is
  not an independent mathematical validator.
- Mapped-candidate accounting is established; total model-plus-mapped
  validation work is not.
- The finite oracle covers only its 12-combination fixture and cannot establish
  global optimality for the campaign.
- No holdout, production vehicle, physical ECU, HIL, safety, or deployment
  evidence is included.
