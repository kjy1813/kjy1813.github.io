# M1 host partition invariant expansion

**Recorded:** 2026-12-07 (KST). This work was CPU-only; no CUDA device query or kernel launch was performed.

## Collaborator update reviewed

The latest GitHub Pages `SIG_compiler_project/log.md` includes an independent M1 review. Its Grid Y finding is already addressed in the current source: all GEMM launch paths validate the number of rows against the fixed `sm_87` Grid Y contract, and `host_contracts.cpp` checks the maximum valid row count and the first invalid count. The project correctly labels this as an architecture-specific contract, not runtime device discovery.

Other unresolved review items remain open, notably the absence of an actual CUDA completion-driven scheduling experiment, GPU sanitizer/timeline evidence, and device-property recording. They were not represented as completed by this change.

## Change

Expanded `test_row_partition_invariants()` to enumerate every matrix row count from 1 through 257 and every valid slice count `1 <= S <= M`. Each generated partition must:

- contain exactly the requested number of ranges;
- begin at row 0 and advance contiguously without gaps or overlaps;
- contain only non-empty ranges accepted by `validate_row_range()`;
- end exactly at M.

This strengthens host evidence for uneven partitions, one-row slices, and slice-count-at-row-count boundaries. It does not prove GPU writes or memory safety.

## Verification

- Project container was confirmed running; host CUDA Toolkit is 13.2.86.
- Built `/workspace/build/m1` inside the existing `dev` container.
- `ctest --test-dir /workspace/build/m1 --output-on-failure`: 2/2 passed.
- `/workspace/build/m1/rtmlir_host_contracts`: `host kernel contracts passed`.
- No GPU launch, sanitizer, profiler, benchmark, package change, or container lifecycle change was performed.

## Evidence boundary / next gate

The exhaustive finite host sweep checks the `partition_rows()` result for M up to 257 only. GPU numerical correctness beyond the earlier encoded small fixtures, Compute Sanitizer, device properties, real completion-boundary dispatch, timing, and performance remain unverified. Obtain a safe non-conflicting GPU window before those activities.
