# Session 20261230-120509-KST-SISYPHUS-JUNIOR-P07-CFGR-PR6 — P07 CFGR report

- Start / end (KST, UTC+09:00): `2026-12-30 12:05:09 KST` / `2026-12-31 02:00:46 KST`
- Agent / platform / environment ID: Hephaestus with delegated OpenCode workers; sanitized source snapshot; no host or device identifier published
- Task IDs / track: PR #6 / E/E CFGR P07
- Status: `REVIEW`
- Base commit / branch: source base `768228b`; dirty source snapshot; branch/remote state not changed here
- Source changes (files, commit, PR): CFGR multi-search, bridge, tests, and sanitized research report changed locally for existing PR #6; this record does not assert a future commit.
- Objective / requirement / hypothesis: record P07's matched-budget CFGR development result and preserve P06 failure history without a superiority or novelty claim

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 2026-12-30 12:05:09 | Read existing PR #6 source/tracking and the frozen P07 preregistration and analysis records | completed | P07 raw manifests/records remain `LOCAL_ONLY`; no private path, seed, or raw log is copied here |
| 2026-12-30 | P07 train-only campaign: four anonymized input cells, five repeats, eight arms, 160 rows | 140 `candidate_found` rows exit 0; 20 `search_limit_reached` rows exit 1 | All 160 rows were attempted, started, parseable, and feasible; 140 were harness-labeled `validated_candidate`, 20 were `not_validated` due to explicit search limits |
| 2026-12-30 | Post-hoc candidate revalidation equivalent to the frozen bridge `--validate-candidate` path | 160/160 reproduced; process exit code is not published in sanitized evidence | Feasibility, objective fields, and candidate identity reproduced; this reuses the production validator and is not an independent mathematical validator |
| 2026-12-31 02:00:46 | Create this sanitized session report | 0 | No raw paths, personal information, host details, or seed values included |

Run-level KST timing: `UNKNOWN`. The retained raw evidence and sanitized P07 analysis do not expose verified per-run KST start/end timestamps. The session start/end above are this report's observed work-session bounds, not campaign run bounds.

## Technical decisions and alternatives

- P07 tested the from-input bounded multi-reallocation path, not a renamed version of the original one-function prototype. Candidates were retained only after the existing full mapping/objective path reported feasibility and objective improvement over the incumbent.
- The registered mapped-candidate cap and wall/E2E caps were recorded, but equal mapped-candidate counts do not prove equal total validation work because model-level validation inside candidate construction was not counted.
- Across all 20 matched repeats, every non-Local arm had the lower exact objective than Local, while `four_incremental`, ordinary multi, all CFGR variants, and CFGR combined full tied each other. This is a negative ablation result for the graph/route guidance and incremental path on these train-only inputs.
- The true P07 algorithm statement is bounded conflict/structural/validation-guided ordering plus full candidate validation and explicit search-limit status. Later winning/final graph telemetry was added after P07 and is not measured by these runs.

## Problems and failed attempts

- P06's 160 pre-spawn `launch_error` records remain preserved and are not pooled with P07. P07 is a distinct campaign, not a retry or continuation; no rerun was performed.
- The 20 `search_limit_reached` rows returned feasible candidates but are not harness-labeled validated candidates. They remain included in accounting and matched objective tables.
- The post-hoc validator reuses the frozen production implementation, so it is not a mathematically independent validator.
- R08 calibration, R12/R13 prework, and unrelated SDV metrics are not pooled with P07.

## Verification

- Public sanitized result: [`CFGR-MULTI-DEVELOPMENT-20261230.md`](../../docs/CFGR-MULTI-DEVELOPMENT-20261230.md).
- Campaign accounting: 160/160 expected rows present, attempted, started, and parseable; 140 `candidate_found` / exit 0; 20 `search_limit_reached` / exit 1; 0 launch errors, external timeouts, unsupported rows, or incomparable-budget rows.
- Feasibility: 160/160; harness quality labels: 140 validated, 20 not validated.
- Matched objective result: Local lost all 20 matched comparisons against each non-Local arm; all non-Local arms tied on the exact objective in all 20 matched repeats.
- Post-hoc validation: 160/160 reproduced feasible status, objective fields, and candidate identity, with the independence limitation above.
- `NOT_RUN`: no holdout, no rerun, no host reservation, no new telemetry-cost measurement, no production/vehicle/HIL measurement, and no independent human approval.
- CI: pending for the documentation change; no CI result is claimed here.

## Results and limitations

P07 provides bounded engineering evidence that the tested CFGR multi path ran with complete row accounting and preserved explicit search limits. It provides no evidence of CFGR objective improvement, fair equal-work runtime advantage, novelty, generalization, global optimality, safety, deployment readiness, or production validation. The campaign is train-only, descriptive, and limited by unmeasured total validation work and the finite oracle's narrow 12-combination fixture.

## Handoff and sync

- Source provenance: base `768228b`, dirty snapshot; no future documentation commit is claimed in this report.
- PR #6 remains `REVIEW`; independent human approval is absent and CI is pending.
- Documentation/raw synchronization: `NOT_SYNCED` in this session. Raw evidence is `LOCAL_ONLY`; only the sanitized result is linked above.
