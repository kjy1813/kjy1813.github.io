# TS-SW-001 — Provenance fixture discovers an enclosing Git repository

- Track / owner: SW-03 / Hephaestus (OpenCode) and delegated debugging agent.
- Observed 2026-12-18 KST; status: FIXED_PENDING_VERIFICATION until the updated PR #5 hosted check completes.
- Affected source at observed failure: `57214ca14f1f537450e1be6fd534d4ea546675bc`; test `sdv-integration/tests/runtime_baseline_build_provenance.cmake`.

## Symptom and evidence

GitHub Actions PR #5 run `50097888884`, job `154461348379`, built successfully but CTest failed 1/16: `runtime_baseline_build_provenance` reported `unknown Git fixture manifest is missing "source_commit": null`. The same suite passed on the AGX host when its build directory was outside any Git repository. The CI result was not treated as a passing check or hidden by a retry.

## Hypotheses and investigation

1. The no-Git fixture could discover a parent repository because CI places the build directory inside the checkout.
2. The no-Git manifest could be rendered incorrectly despite failed Git queries.
3. The generated provenance header could be stale because the second build reuses a previous artifact.

In a disposable enclosing repository, the delegated debugger reproduced the failure before changing the test. The no-Git fixture reported its outer repository's commit and `source_dirty=true`, rather than null values. Git searches ancestor directories when the copied fixture has no `.git`; local `/tmp` and the hosted checkout therefore have different ancestry. Running the Git query with a command-scoped `GIT_CEILING_DIRECTORIES` at the sandbox boundary made the same fixture report no repository. This directly supports hypothesis 1; the real Git output, rather than a stale header or malformed JSON, explained the symptom.

## Fix and verification

The fixture now sets `GIT_CEILING_DIRECTORIES` only for its unknown-source configure and build processes. The production implementation and the assertions requiring both `source_commit: null` and `source_dirty: null` remain unchanged. No global Git configuration or system setting was changed.

- Failing-first disposable nested-repository reproduction: same null assertion failed before the change, passed after it.
- Delegated full CI-like build and CTest inside a disposable enclosing repository: 16/16 passed after the change.
- Lead reran the actual CMake test script under a separate temporary Git worktree as the enclosing repository; exit 0.
- `git diff --check` passed. No AGX performance benchmark was rerun for this test-only fix.
- Next: push a normal commit and observe PR #5's new hosted C++ check. Do not claim hosted success until it completes.

## Limits

The nested reproduction used Linux, CMake 3.28.3 and Git 2.43.0; other operating systems and Git versions have not been independently verified. This incident concerns test isolation, not a demonstrated defect in the recorded runtime results.
