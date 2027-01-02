# Correction revision 1

Status: `CORRECTED_PASS_WITH_LIMITATIONS`. This append-only revision supersedes v1 interpretation and unsupported provenance claims. It does not alter or replace any raw bundle, v1 analysis, v1 summary, v1 manifest, preregistration, frozen estimate, order file, command ledger, or checksum inventory. No workload, benchmark, holdout, build, install, setting change, commit, or push occurred.

## Corrected classification and quantiles

- The five labels are five single-worker user-space dispatch configurations. They are not operating-system schedulers and do not compare Linux scheduling classes.
- Every reported quantile from v1 `analyze.py` uses `sorted_values[floor((n-1)*p)]` without interpolation. Calling this nearest-rank was incorrect.
- The pre-outcome frozen estimate values remain A/B/C = 1,288,562 / 5,792,432 / 3,343,790 ns because they were actually used. They are floor-index 0.95 order statistics, not nearest-rank p95 values. For the same 50 calibration samples, nearest-rank 0.95 values would be 2,101,501 / 5,796,624 / 3,347,822 ns. The discrepancy is material for A and no post-outcome replacement is made.
- The estimates remain empirical configured values, not exact execution costs, WCET, feasibility evidence, or guarantees.

## Identity and forecast scope

- Revision 1 derives the exact expected result identity set from each immutable `config.json`: `(config run_id + repetition, task_id, sequence)`. Across 93 bundles, 2,850 expected identities equal 2,850 result rows and 2,850 unique observed identities. Every trace-enabled selected-decision identity equals its corresponding observed result identity; 2,700 selected identities are covered because trace-off intentionally retains none.
- This proves configured job/result identity conservation and selected-decision linkage only. It does not prove the runtime consumed the exact forecast set.
- `result.csv` and `decisions.csv` contain neither `forecast_index` nor forecast `estimated_cost_ns`. Config, argv, and source retain the intended generated schedule and configured costs, but runtime forecast-index/cost consumption is not independently observable in this archive. The v1 exact-forecast wording is therefore withdrawn.

## Reproducible order and trace-pair derivations

- Group order is now derived and archived: sort every `SELECTED` decision by `event_sequence`, group by `selected_sequence` 0-9, and concatenate `selected_task_id`. Main counts reproduce batch `BCA` 50/50 early and `BAC` 50/50 late; per-job EDF reproduces early `ACB` 27 and `BCA` 23, and late `ABC` 16 and `BAC` 34. Guard 0 reproduces `BCA` 30/30; guard 1 ms reproduces `CBA` 30/30.
- Method execution order is a fixed cyclic rotation retained by `run_study.sh` and `order.tsv`. No RNG draw, generated permutation artifact, or other evidence proves the preregistered seeded-randomization statement.
- Phase-first order is method-imbalanced: cost-slack early/late first = 0/5; EDF batch 2/3; EDF per-job 4/1; fixed-guard 4/1; release-EDF 2/3. Overall alternation does not remove this method-specific order confound.
- The v1 trace-pair numbers came from an unarchived helper using a different median convention and are superseded. Revision 1 pairs the five immutable trace blocks and uses the declared floor-index p50 within each block/task. Task-C on-minus-off deltas are +47,565, +15,427, +328,887, +62,865, and +53,493 ns; their floor-index p50 is +53,493 ns, range +15,427 to +328,887 ns, positive 5/5. Task A and B floor-index paired-delta p50 values are +61,173 and +31,268 ns. These are descriptive paired observations, not causal tracing overhead.

## Guard tradeoff across all tasks

Guard 1 ms versus guard 0 changed behavior without changing the 90/90 on-time terminal count in either condition.

| Metric, guard 1 ms minus 0 | Delta |
|---|---:|
| Task A response floor-p50 | +984,550 ns |
| Task A response floor-p99 | +823,659 ns |
| Task B response floor-p50 | +4,286,104 ns |
| Task B response floor-p99 | +4,149,076 ns |
| Task C response floor-p50 | -4,832,454 ns |
| Task C response floor-p99 | -4,974,985 ns |
| Queue delay floor-p50 | -505,991 ns |
| Queue delay floor-p99 | +813,196 ns |
| Queue delay maximum | +769,867 ns |
| Queue high-water maximum | +1, from 2 to 3 |
| Makespan floor-p50 | +827,116 ns |
| Completed jobs/s floor-p50 | -0.030 jobs/s |
| Decision duration floor-p99 | -20,928 ns |

Guard 1 ms additionally retained 30 `NOTIFIED_OR_SPURIOUS` waits totaling 25,833,477 ns, maximum 974,509 ns. Thus C latency improved while A, B, queue tail/high-water, makespan, and throughput worsened. This is a measured fixture-specific tradeoff, not a general benefit or causal scheduler ranking.

## Provenance and reproducibility correction

- `source-snapshot.tar.gz` is hash-preserved but is not a complete buildable snapshot. Its archived `common-platform/CMakeLists.txt` references six omitted files: two common-platform tests and four tools/source files listed in `corrected-analysis.json`. It also lacks a complete repository/build context.
- The measured binary is not archived in the bundle. `prestudy-sha256.txt` records an ephemeral `/tmp` path and digest, but a future reviewer cannot recover or relink the binary from this evidence alone. The snapshot and digest are provenance observations, not a reproducible binary supply chain.
- The original CTest 26/26 record establishes that the then-current workspace and binary passed; it does not prove the source tarball can rebuild that binary.
- Raw argv and bundle metadata contain local paths. The correction adds no new machine identity, network, credential, or secret data and remains local `NOT_SYNCED` pending sanitation.

## Reproduction and preservation

From this correction directory:

```sh
python3 test_correction.py
python3 derive_correction.py > corrected-analysis.reproduced.json
cmp corrected-analysis.json corrected-analysis.reproduced.json
sha256sum -c v1-sha256.txt
sha256sum -c sha256sums.txt
```

`v1-sha256.txt` freezes all top-level v1 interpretation/provenance artifacts. The parent `raw-sha256.txt` continues to freeze every raw run bundle and log. Revision checksums cover the derivation source, test, corrected analysis, report, manifest, and latest pointer.
