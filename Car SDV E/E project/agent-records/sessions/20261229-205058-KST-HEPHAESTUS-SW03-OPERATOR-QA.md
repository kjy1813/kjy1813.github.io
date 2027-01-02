# Session 20261229-205058-KST-HEPHAESTUS-SW03-OPERATOR-QA — operator mode review

- Start / end: start not captured; record created 2026-12-29 20:50:58 KST.
- Agent / track: Hephaestus and delegated OpenCode reviewers / SW-03.
- Status: BLOCKED for research execution; functional validation only.
- Branch / source: `sdv/SW-03-runtime`; exact base commit not rechecked in this session. Operator-mode changes remain local and uncommitted; PR #5 was not updated or merged in this session.
- Objective: protect the fairness and provenance of a separate operator-controlled repeated comparison without changing services or system security settings.

## Work and verification

- Updated the operator study runner, support module, tests and integration README. The runner validates paired execution order, actual arguments and declared controls against preregistration, and checks runtime bundle and per-job evidence. Existing strict-mode execution and prior study artifacts were not modified.
- `python3 -m pytest tests/operator_study_test.py -q`: exit 0, 57 passed.
- Independent read-only review reported no further demonstrated material defect in the inspected final preflight and freshness checks; this is not a proof of correctness.
- A small synthetic functional exercise used the actual runtime, five counterbalanced pairs and three jobs per run: 10/10 processes completed successfully; each had three valid freshness observations. This is not a performance experiment or policy ranking.
- Raw `python -m pytest -q` across the integration test directory reported 58 passed and 14 errors: script-oriented tests require a `root` argument rather than a pytest fixture. Both affected direct-script harnesses exited 0 when run with the existing offline tool environment.
- Existing local CMake tools configured and built successfully; the CTest subset excluding the source-mutating build-provenance test passed 29/29. The omitted test was not run because it invokes Git staging and commits.
- Python LSP diagnostics unavailable: basedpyright was not installed, and installation had previously been declined.

## Limitations and handoff

- Functional QA artifacts remain in private temporary storage and may be ephemeral; no raw paths, host data or private environment dumps are published here. The retained binary SHA-256 was `b96ea4d7d1fab190d782a6267899e3625deefc039910a42f5034f839a8d657a1`.
- The operator mode does not scan every same-UID process and does not establish foreign-UID exclusion or CPU/GPU isolation. Clock uncertainty settings are assumptions; synthetic source samples do not prove independent-ECU freshness.
- A new preregistered research policy comparison has not been launched. The project's requirement for an isolated local testbed is not established by available evidence; owner confirmation is required before proceeding. The previously stopped strict-mode study must not be resumed.
- No performance result, causal ranking, production or hard-real-time claim is made. Record is local `NOT_SYNCED`; no commit, push, or merge occurred in this session.
