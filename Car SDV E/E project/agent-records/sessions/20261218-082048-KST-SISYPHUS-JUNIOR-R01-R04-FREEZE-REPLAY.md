# Session 20261218-082048-KST-SISYPHUS-JUNIOR-R01-R04-FREEZE-REPLAY — two-phase mapping evaluation

- Start / end (KST, UTC+09:00): 2026-12-18 08:20:48–08:44:16 KST; review continuation 08:53–09:00 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / AGX host; no new environment ID
- Task IDs / track: R-01 / R-04 / EE-03 / P1
- Status: REVIEW
- Base commit / branch: `8ae0cad1b8e0a2c53cf95f539e9a1427736fffcc` / `sdv/EE-02-mapping-validator`
- Source changes: local NOT_SYNCED; no commit, push, merge or PR requested
- Objective: correct independent-review blockers in the initial `sized-v1` holdout workflow without making secrecy, statistical-independence or enforced no-tuning claims.

## Review findings and red evidence

- Duplicate Python and C++ scalar options used inconsistent first/last replacement semantics. A live duplicate-partition run labeled the outer evaluation as holdout while the nested provider actually used validation.
- Every sized invocation required and emitted train, validation and holdout seeds. Training therefore consumed and exposed future holdout configuration.
- The old record hard-coded `same_candidate_indices=true` but did not emit the vectors or model/topology/config identities. A raw SciPy incumbent could trigger holdout validation even when source C++ validation failed.
- Failing-first regressions produced `FAIL: Python CLI rejects duplicate singleton options`, `FAIL: C++ bridge rejects duplicate singleton options`, and a strict C++ compile failure when tests requested a one-seed fixture config.

## Corrected contract

- Python and C++ reject duplicate singleton options; only assignment-node and route-candidate vectors remain repeatable.
- One provider invocation accepts one partition seed and emits only that seed. `mapping_milp.py` accepts train/validation solves and writes a frozen artifact only after C++ source validation succeeds.
- The artifact records exact assignment-node and route-candidate vectors, source validation, and canonical SHA-256 identities for source model, topology, objective, partition-invariant fixture configuration, source config, candidate and source validation.
- `mapping_holdout.py` is a separate evaluator requiring the artifact and explicitly supplied holdout seed. It verifies and revalidates source state before generating holdout data; tampering, topology/config mismatch or source rejection prevents holdout validation.
- No-tuning and one-time holdout use are documented experiment policy. The local provider remains inspectable, hashes provide deterministic integrity/identity checks rather than signatures, and distinct seeds do not prove statistical independence.
- The review continuation rejects a holdout seed equal to the frozen source seed before provider execution. It accepts only the provider's completed feasible and infeasible validation pairs as evaluated outcomes; invalid/unsupported validation states are operational `provider_error` results with exit code 2.

## Verification

- Fresh strict normal CMake/Ninja build and CTest: 25/25 passed; post-final-edit rerun passed 25/25 in 27.37 s.
- Fresh strict optional installed-NumPy 1.26.4/SciPy 1.11.4 build and CTest: 28/28 passed; post-final-edit rerun passed 28/28 in 32.31 s.
- Focused tests cover duplicate options, one-seed generation, no-incumbent/source-rejection `not_run`, explicit vectors/hashes, successful source/holdout replay, topology-hash tampering and altered candidate rejection.
- Python byte compilation and the programming no-excuse audit passed with zero violations. Changed Python modules remain at or below 247 pure lines.
- Manual CLI QA exercised both help surfaces, duplicate `--partition` rejection, a real four-function train solve/oracle/artifact write and separate holdout replay. All nine replay identity checks were true; source and holdout C++ candidates were feasible. The artifact contained no holdout field or seed.
- `clangd` and `basedpyright` diagnostics remain unavailable because installation was previously declined; strict GCC warnings, executable tests and Python audits are the available static gates.
- Failing-first `test_mapping_holdout.py` initially failed same-seed and provider-error checks while real feasible and infeasible cases passed. After the fix, the focused provider/replay/MILP CTest slice passed 7/7. The real 64-function source-seed-1 candidate evaluated holdout seed 1001 as `infeasible`/`infeasible_mapping` with exit 0; a fault-injected invalid provider validation produced `provider_error` with exit 2.

## Limitations and handoff

Synthetic host correctness only. No AGX performance benchmark, calibrated workload, scalable 16/32/64 solve, secret seed store, signed artifact, statistical-independence proof, physical network result, global route-space proof or architecture conclusion was produced. Work remains local NOT_SYNCED for lead review.
