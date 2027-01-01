# Session 20261219-033649-KST-SISYPHUS-JUNIOR-R05-COMPARE

- Start / end: 2026-12-19 03:36–03:46 KST
- Agent / platform: Sisyphus-Junior (OpenCode) / NVIDIA Jetson AGX Orin
- Task: R-05 / EE-03 / P1
- Base commit / branch: `51cb1da9cbb36baf2534d830a184da3407cf8654` / `sdv/EE-02-mapping-validator`
- State: local NOT_SYNCED; no commit, push, install, global setting or runtime change requested or performed

## Objective and changes

Deliver one bounded, serial, same-source comparison of the existing SciPy finite-route solver and the uncommitted scenario-aware constructive plus move/swap search at 8/16/32/64 functions under nominal and robust objectives. Add the missing local-search-to-frozen-artifact adapter, freeze all validated candidates, commit their identities before selecting a distinct holdout, and replay every fixed candidate without tuning.

Added `mapping_local_search.py` and an end-to-end regression using the existing frozen artifact and holdout evaluator. The adapter validates the C++ search vectors and objective again before writing an artifact, freezes valid incumbents even when search ends by a bound, and leaves missing/invalid candidates unfrozen. It does not add a new artifact schema or optimize holdout.

## Failing-first and verification

- Initial adapter test failed because `mapping_local_search.py` did not exist and produced no JSON. After implementation, the first run against the prior scale binary still produced no artifact because that stale binary lacked the local-search mode; a fresh current-source build resolved the environment mismatch without changing code semantics.
- Focused real-provider adapter test passed completed-candidate/oracle/freeze/replay and zero-wall-time incumbent/freeze/replay cases.
- Release build succeeded with strict `-Wall -Wextra -Werror -pedantic` targets.
- Full optional-SciPy CTest passed 32/32 in 30.45 seconds, including the new adapter test; the final post-help-fix rerun passed 32/32 in 31.15 seconds.
- Python byte compilation and the programming no-excuse audit passed; adapter/test pure LOC are 201/132. The adapter is in the warning band and should be split before a future feature adds substantial behavior. `basedpyright` remains unavailable because installation was previously declined.
- Manual CLI surface: 16 serial train commands and 16 post-freeze holdout replay commands ran through the actual provider; 16 artifacts exist, all source/holdout identity checks passed and all holdout outcomes were feasible.
- Archive JSON parse passed for 51 files; candidate commitment hashes and full archive checksums passed. Privacy scan found no personal paths, credentials, private keys, MAC addresses or private endpoints.

## Results

SciPy was exact within finite routes through F=32. Both F=64 solves retained validated incumbents at 0.7347% nominal and 0.3863% robust gap after the internal 30-second limit. The heuristic terminated locally optimal in 24/48/96/192 evaluations and about 4–250 ms internal time, but its train objective was 4.956–9.856% above SciPy's exact/bounded incumbent. At F=8 the complete oracle matched SciPy and did not match the heuristic for either objective.

The operator-authored session record states that all 16 candidates were hash-committed before selecting seed `6364487958382037538` from OS randomness. Every unchanged candidate replay record is feasible; heuristic holdout objective was 3.664–10.841% above the paired SciPy candidate. No external timestamp, signature, append-only service or independent observer verifies the claimed chronology, so this is operator attestation rather than proven separation.

## Evidence and limitations

Evidence: [run summary](../experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/summary.md), [manifest](../experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/manifest.json), [results](../experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/results.json), [candidate commitment](../experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/candidate-commitment.txt), [holdout reveal](../experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/holdout-reveal.txt).

One fixed-order observation on a limited synthetic four-node chain family cannot establish repeatability, statistical independence, scaling, global route optimality, calibrated application performance, physical network behavior or broad algorithm superiority. SciPy and C++ receive equal internal limits but start those timers after different startup/model-construction boundaries; full-process BusyBox timing is reported separately. Seed 303 remains reused validation from the earlier study and was not used here.

## Additive correction after Oracle review

The initial derived summary/results juxtaposed raw reduced-unit SciPy bounds with C++ numerator-unit incumbents. Canonical schema v2 now records raw bound, divisor 2,000,000 and numerator-equivalent bound separately; gaps and outcomes are unchanged, and v1 files are preserved. Repository search found no archived preimage or patch for the asserted benchmark-executed adapter hash, so the prior help-only characterization is not independently verifiable. See `provenance-correction.md` and `correction-audit.txt`. No benchmark or holdout command was rerun.
