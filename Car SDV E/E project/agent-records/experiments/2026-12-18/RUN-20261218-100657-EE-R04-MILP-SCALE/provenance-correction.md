# Provenance correction - seed 303 classification

Recorded: 2026-12-18 11:32 KST. This correction changes interpretation only; it does not add or rerun an experiment.

## Correction

Seed 303 was already exposed and used at 07:52 KST in `agent-records/sessions/20261218-073633-KST-SISYPHUS-JUNIOR-R01-R04-SIZED-FIXTURE.md`, before this scale study began at 10:06 KST. The scale study did freeze its ten seed-101 train candidates before its run-local commitment reveal at 10:15 KST, and no post-reveal tuning occurred, but that run-local sequence did not make seed 303 untouched, fresh, independent, or held out from the broader development process.

Accordingly, the ten seed-303 records are reclassified as **previously exposed, reused validation replays**. They show that the ten unchanged frozen candidates were validator-feasible on that known validation seed. They are not fresh independent holdout evidence, an independent replication, evidence of statistical independence, or holdout optimality.

No new benchmark, replay, holdout, solver invocation, candidate replacement, or post-outcome tuning was performed for this correction.

## Preserved evidence

The following historical artifacts remain unchanged: `holdout-reveal.txt`, `preregistration.md`, `config.json`, `results.json`, every file under `raw/`, and every file under `candidates/`. The original scale session chronology remains in its session report with an appended superseding correction.

Before correction, integrity anchors were:

- `manifest.json`: SHA-256 `cb4876c0dd9d52af173ec72b266b6770005586d7d25b3a85b632962f9aa57a61`, 3370 bytes.
- `summary.md`: SHA-256 `a215ed709927602d0eaeb869fd94c8b83a08468ec2282b1061c844faef576a3e`, 8011 bytes.
- `sha256sums.txt`: SHA-256 `028dc58d8a445b8b74b4a947d402ca0186fecf5292982de34404a8d525377277`, 9945 bytes.
- `holdout-reveal.txt`: SHA-256 `449f968d14f6f93b514f5cde99aab7d9c0b03f302a53b2847d1de090cf317a40`, 233 bytes.

The corrected checksum index changes only the canonical summary hash and adds this correction file; unchanged historical artifacts retain their original hashes. `manifest.json` records the old anchors and the new checksum generation.
