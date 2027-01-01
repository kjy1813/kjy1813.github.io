# EE-R05 V7 development result

Status: `DEVELOPMENT_RESULT_PUBLISHED; HOLDOUT_NOT_RUN; REVIEW_REQUIRED`

This report records the development selection for the fresh V7 cycle. It does
not report a holdout model, holdout replay, inference, or performance success.
The existing V4, V5, and V6 failure/stop records remain preserved and are not
rewritten by this report.

## Development result

The frozen development selection anchor records 25/25 admissible development
rows, with zero row failures. The exact selectable-method medians are:

| Method | Exact median reduction | Approximation | Selection status |
|---|---:|---:|---|
| `cycle` | `0/1` | 0% | Does not qualify |
| `four_incremental` | `37379/745762` | approximately 5.012% | Qualifies |

Under the preregistered rule, `four_incremental` is selected because it is the
only qualifying selectable method. The frozen selected rows are one row from
each block: `r05`, `r09`, `r13`, `r17`, and `r21`. Five paired `local` rows are
also retained as the local comparison triplets. This is development-selection
evidence for the finite synthetic study, not a general optimization,
production, hardware, global-optimality, or statistical-independence claim.

## Independent byte and status verification

The public selection anchor is pinned to publication commit
`7b6139faf4026078eb2884af1422bbab34aab4f3`. Its SHA-256 is
`d7ccfbcfe1e8d52caee05f12d0652b756c84f1700215dc3434cf59849e02d5e2`, matching
the committed sidecar. Independent verification of the available private raw
source found:

- all 30 artifact, receipt, and private-evidence hashes for the five selected
  and five paired-local triplets match the frozen anchor, including byte counts;
- the selection-result digest matches `a49ab3592b7b66f1fde0b555ddc3818434445adf1e7e2847a0f686cff1a21761`;
- all 25 rows are admitted and have zero outer/verifier status;
- the declared development launch-manifest digest matches the available
  seed-bearing manifest bytes.

These checks establish byte consistency for the available source. They do not
establish authenticity, chronology, same-user replacement resistance, native
loader closure, or statistical independence.

## Locked holdout: NOT RUN

The five-selected holdout is locked by the companion preseed anchor but remains
`NOT_RUN` and `NOT_AUTHORIZED`. Its success criterion is only `5/5` evaluated
rows with `holdout_feasible=true`; it has no baseline comparison and cannot be
used to claim one-percent superiority.

Before any holdout model is generated or replayed, the exact seed-bearing
launch manifest must be privately retrieved through an independent source and
compared byte-for-byte with the declared manifest. No independent private
storage or second source was provided for that comparison. Therefore there is
no authorization to generate the holdout model, reveal/use holdout seeds, run a
replay, or claim holdout success. Seed values, absolute private paths, secret
material, and private raw contents are intentionally not published.

## Preserved negative history and review gate

- The V4 fresh study remains permanently stopped before its first row after a
  pre-row environment capture mismatch; no performance row was attempted.
- V5 remains permanently stopped after its first-row supervisor/protocol
  failure, with no usable observation.
- V6 remains permanently stopped before fresh seed generation because its
  Stage B output-directory precondition failed; no performance row was attempted.
- The current V7 development result is available for independent review only.
  No merge is authorized before independent approval.

Canonical evidence: `V7-DEVELOPMENT-SELECTION-ANCHOR-20261229.json` and the
companion V7 preseed holdout anchor in this directory. This markdown is a
sanitized summary; it does not replace the retained failed originals or private
raw evidence.
