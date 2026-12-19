# Additive correction: objective-bound units and provenance strength

Recorded after Oracle review. No solver, heuristic, holdout, candidate generation or tuning command was rerun. Raw and preregistered artifacts remain unchanged.

## Scientific result correction

The prior canonical summary/result placed exact C++ objective numerators beside `mip_dual_bound` without stating that the latter is in reduced integer units. Every raw SciPy record contains `solver_objective_scale_divisor=2000000`. Canonical schema v2 now retains the raw reduced-unit objective/bound, the divisor and the derived numerator-equivalent bound as separate fields.

Example: F64 nominal raw objective `9593318.0`, raw bound `9522834.0`, divisor `2000000`, numerator-equivalent bound `19045668000000`, C++ incumbent numerator `19186636000000`, raw reported gap `0.007347197288779544`. The gap was already correct and is unchanged.

## Preserved superseded derivations

- `results-v1-uncorrected.json`: SHA-256 `c4ffda92d61d19ccf5ab2e88743bff4c25dfc0d479f59d4009e21e157584a57b`.
- `summary-v1-uncorrected.md`: SHA-256 `96752a6106655495de1502dc0a7bb6b9f302c74ad02ac8eaef3bfb076c949a42`.
- Previous checksum index: SHA-256 `21ef99ba883b004591fdec3af870d42e661600433eb516ee05a15ab26178bd85`; retained as `sha256sums-v1-before-correction.txt`.

## Raw anchors

- SciPy nominal F8/F16/F32/F64: `3b574e8f...`, `9bcd1d09...`, `375e1e8c...`, `cdfdcfef...`.
- SciPy robust F8/F16/F32/F64: `6187f69d...`, `d90bf3de...`, `b58cddfa...`, `e60a9238...`.
- Preregistration: `a2b157853faad40453aa926c777d97b83cacd10b2c738ebe2da612a6f7cb4794`.
- Candidate commitment: `191f00fd9bb8f8a9895962903d0fd90b4c1c63d4f42126b318cf7330dfda7945`.
- Holdout reveal: `f8eefc64e5db30b102a027e9d69356310e460336ee059d01e41fe1a963cf6606`.

The abbreviated raw hashes above are pointers; the checksum files contain complete values.

## Provenance downgrade

`candidate-commitment.txt` and `holdout-reveal.txt` contain operator-authored timestamps and statements. They have content hashes, but no external timestamp, signature, append-only service, or independent observer proves when they were created relative to seed selection. The chronology is therefore operator-attested, not externally verified.

`source-hashes.txt` records an asserted benchmark-executed adapter hash and a final source hash. Repository search found neither the executed preimage nor a patch connecting it to the final source. The earlier “help-only” assertion cannot be independently checked from archived materials and is withdrawn as a verified claim. The executed preimage remains unavailable.

## Unchanged outcomes

Candidate vectors/hashes, train and holdout raw JSON, solver statuses, objectives, bounds, gaps, process timings, holdout feasibility outcomes and the no-rerun/no-tuning statement are unchanged. The correction changes unit labeling, comparable derived bounds and provenance strength only.
