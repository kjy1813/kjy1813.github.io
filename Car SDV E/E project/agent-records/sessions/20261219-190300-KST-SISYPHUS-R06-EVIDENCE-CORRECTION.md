# Session 20261219-190300-KST-SISYPHUS-R06-EVIDENCE-CORRECTION

- Start / end: 2026-12-19 19:03-19:18 KST
- Agent / task: Sisyphus-Junior (OpenCode) / R-06 evidence correction
- Status: REVIEW / local `NOT_SYNCED`
- Source: no runtime source change; measured dirty base remains `0bad49614b86197daba022400a5369d055d2a747`

## Objective and actions

Apply Oracle review corrections append-only to `RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE`, preserving every raw and v1 byte. No workload, benchmark, holdout, build, install, setting change, commit, push, or publication occurred.

- Froze all top-level v1 interpretation/provenance artifacts in correction-local `v1-sha256.txt`; parent `raw-sha256.txt` remains the raw-run inventory.
- Added dependency-free failing-first tests and deterministic derivation for configured result identities, selected-decision identities, worker orders, trace pairs, floor-index quantiles, phase-first counts, guard tradeoffs, and source/binary limitations.
- Corrected five method labels to single-worker user-space dispatch configurations, not OS schedulers.
- Corrected quantile naming to `sorted[floor((n-1)*p)]`. Frozen values remain unchanged because they were used pre-outcome, while nearest-rank comparison values are disclosed.
- Qualified identity scope: 2,850 configured result identities and 2,700 trace-enabled selected identities pass, but exact forecast index/cost consumption is unproven because both CSV schemas omit those fields.
- Replaced unsupported seeded-randomization/balance wording with fixed cyclic order and exact per-method phase-first imbalance.
- Archived previously missing order and trace-pair derivations. Floor-index task-C trace deltas are +47,565, +15,427, +328,887, +62,865 and +53,493 ns; descriptive only.
- Reported guard tradeoff across every task: guard 1 ms improves C p99 by 4,974,985 ns but worsens A/B p99 by 823,659 / 4,149,076 ns, queue p99 by 813,196 ns, high-water by one, and makespan p50 by 827,116 ns.
- Corrected reproducibility: source tar omits six files referenced by archived CMake and the binary is not archived. Prior build/test records do not make the tar independently buildable.

## Verification and handoff

- Expected RED: correction test failed because `correction_core` did not exist.
- GREEN: correction test and Python compilation pass; derivation reproduces byte-for-byte.
- 93-bundle config/result/decision hash and identity audit passes; raw, v1, and correction checksum audits pass.
- Python no-excuse audit passes. Python LSP remains unavailable by prior installation decision.
- CTest was not rerun because no runtime/build source changed; the original 26/26 record is preserved and explicitly limited to the then-current workspace.
- Evidence: [latest correction](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/LATEST-CORRECTION.md), [report](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/corrections/rev-001/README.md), [corrected analysis](../experiments/2026-12-19/RUN-20261219-184800-SW03-FIXED-GUARD-CPU-COMPARE/corrections/rev-001/corrected-analysis.json).
- Lead should use revision 1 only, retain all non-causal/small-repeat/order/provenance limits, and sanitize existing absolute paths before any publication.
