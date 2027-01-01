# EE-R05 fresh V7 selected-assignment performance-transfer result

Status: `SUCCESS under the preregistered transfer criterion`

This is a new, five-block paired transfer study for frozen `four_incremental`
assignments selected during the V7 development cycle. It evaluates the same
frozen selected assignment and its paired frozen local assignment on each fresh
block. It is not a re-optimization, timing study, algorithm-speed comparison,
or global-optimality result.

## Result

- All 10/10 serial replays were evaluable and feasible: five selected rows and
  five paired local rows.
- The preregistered threshold was an exact median reduction of at least 1%,
  where reduction is `(local objective - selected objective) / local objective`.
- Exact median reduction: `27721/1429031 = 0.01939845951557384`
  (`1.93984595%`).
- Decision: `SUCCESS`.

| Block | Frozen selected method | Paired reduction |
|---|---|---:|
| b01 | `four_incremental` | +1.93985% |
| b02 | `four_incremental` | -2.31543% |
| b03 | `four_incremental` | +1.92629% |
| b04 | `four_incremental` | +3.65895% |
| b05 | `four_incremental` | +2.64625% |

The result is therefore a complete threshold pass for this finite five-block
synthetic transfer study. It does not establish a broad quality improvement,
algorithmic speedup, host-wise generalization, or global optimum.

## Protocol and verification choice

The seedless protocol, row triplets, replay order, decision rule, and capture
requirements were fixed before generating five distinct block seeds. A
seed-bearing manifest was then frozen before the first replay and hashed. Each
block used the same seed for its selected and local replay; selected ran first,
followed by local, with no optimization reruns, retries, substitutions, or
replacements.

This cycle follows the user's revised EE protocol. It intentionally does **not**
perform the former mandatory external independent private-manifest retrieval.
That reduces independent verification of manifest authenticity and chronology;
it does not change the retained local controls: the pre-evaluation frozen
manifest, SHA-256, seed-generation log, exact argv/environment/cwd/status,
receipts, projected results, and raw outer replay stdout/stderr remain preserved
privately. The evaluator consumed provider-internal streams, but those backend
provider-internal stdout/stderr streams were not retained as raw evidence.

## Public identities

- Source commit: `a6e24c5bd69a903e9f2aee32315543f5f2d2e6a1`
- Source tree: `5de5aa1d4bbfb69b5fd087803508f1f729ad9f0f`
- Selection anchor publication commit: `7b6139faf4026078eb2884af1422bbab34aab4f3`
- Selection anchor SHA-256: `d7ccfbcfe1e8d52caee05f12d0652b756c84f1700215dc3434cf59849e02d5e2`
- Public preregistration anchor commit: `8a4c92bb9b648beaba7f1f9453fe11dc210d4d39`
- Public preregistration anchor SHA-256: `fe145ebe954bf82094375bf5c0fbdf4eede86dbc212db1b41be69834dd7e7957`
- Preregistration SHA-256: `f82c3d7e69fab21eafc9ada6346fb7dff9f518ea6b508412d273cfc9ce445f04`
- Frozen manifest SHA-256: `4e3893241d11822e06c605f5cca3044745847e172efe7722807d6ea51089381c`
- Holdout evaluator SHA-256: `94bafab5c095734c278e7ebdefa8a2d93695768a6591e8167cf38c9621c7e3f1`
- Provider executable SHA-256: `525e3ce0b7a28baa21a3484fc6d6eb3a68e557866fc35411e981fbf95af5051f`

## Provenance and retained history limits

This is an operator-trusted, single-worktree evidence record. It does not prove
authenticity, independent chronology, same-UID replacement resistance, native
loader closure, or statistical independence. The study is small (five paired
blocks) and synthetic; it is not a timing result and does not support a global
optimality claim.

An earlier seedless-preflight record contains stale preregistration and public-
anchor hashes. That discrepancy is preserved as historical evidence and is not
erased or overclaimed. The later pre-run identity verification, final
preregistration, and frozen manifest are the internally consistent identities
used for this execution. Original V4/V5/V6 holdouts, prior failed attempts, and
all old raw records remain unchanged in their private/public evidence locations.

Seed values, private paths, and private raw contents are intentionally omitted
from this public report.
