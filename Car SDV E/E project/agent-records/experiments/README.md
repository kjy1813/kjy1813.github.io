# Experiment run index

Canonical published evidence for AGX and optional extensions. Store a run bundle in YYYY-MM-DD/<RUN-ID>/ with `manifest.json` copied from `manifest.template.json`, `summary.md` using RUN-TEMPLATE.md, relevant sanitized config and compact CSV/JSON logs. For a real run set `template` to `false`, populate required values, and use null only where the field permits an unknown/unmeasured value; record that limitation. `source_commit` is the exact source SHA. `terminal_counts` values are nonnegative integers and must sum to `released_count`; `deadline_miss_count` is an independent unique-job count and is never added to terminal counts. `deadline_miss_rate` is null when zero jobs were released, otherwise `deadline_miss_count / released_count`. Run `status` is one of `PASS`, `FAIL`, `INVALID`, `ABORTED`; `NOT_RUN` belongs only in planning/session records. Record links/checksum for approved larger raw files. Never include private or oversized data. Use one ID per actual attempt, even failed or aborted; no overwriting. Use a new run ID for rerun; link previous run. See ../../docs/experiment-matrix.md and ../../docs/validation-plan.md.

| Run ID | Experiment / task | Platform / evidence class | Variant / seed | Status | Manifest / result |
|---|---|---|---|---|---|
| — | — | — | — | — | No actual runs recorded |

Run status: PASS, FAIL, INVALID, ABORTED; NOT_RUN only in planning/session, not actual experiment index. PASS means test passed, not necessarily an improvement.
