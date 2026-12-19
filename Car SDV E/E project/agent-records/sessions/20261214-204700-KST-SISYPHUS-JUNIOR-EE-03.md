# Session 20261214-204700-KST-SISYPHUS-JUNIOR-EE-03 — mapping evaluator and baselines

- Start / end (KST, UTC+09:00): 2026-12-14 20:47 / 2026-12-17 22:07 (interrupted and resumed)
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / local AGX-host workspace / existing sanitized environment records
- Task IDs / track: EE-03 / R-03 / R-04 / P1
- Status: REVIEW
- Base commit / branch: `b6f6c12f6c5fc22552e6a7c3e331281bcb73609a` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): public mapping API, evaluator, routing/greedy/exhaustive modules, focused tests, CMake and documentation; local changes are NOT_SYNCED, with no new commit or PR update
- Objective / requirement / hypothesis: provide independently testable deterministic mapping costs and simple baselines while preserving v0.1 validation semantics and distinguishing heuristic/capped failure from a complete tiny-oracle infeasibility result

## Actual work and observations
| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 2026-12-14 20:47 | Claimed EE-03 in `BACKLOG.md`; inspected public model, validator stages, tests and design records | success | Base and branch matched the requested pushed EE-02 head |
| 2026-12-14 | Added tests before public evaluator/baseline implementation; configured and built `/tmp/opencode/ee03-build` | expected failure | Compiler reported missing candidate/evaluator symbols, establishing the initial red state |
| 2026-12-14 | Implemented evaluator, manual/capacity/communication candidates and exhaustive oracle; ran direct mapping driver | success | Existing validator checks and new baseline checks passed; initial eight-function fixture failed because `D > T` in burst scenario, then passed after correcting the synthetic fixture deadline |
| 2026-12-17 | Audited fixed-point normalization against exact integer arithmetic for 100,000 generated numerator/denominator cases | success | All generated cases matched exact ceiling arithmetic; this was a correctness check, not a performance benchmark |
| 2026-12-17 | Added alternate-route and cap-accounting regression, then ran `mapping_baseline_tests` | expected failure | Route-cap result incorrectly marked a fully enumerated one-assignment space incomplete |
| 2026-12-17 | Corrected assignment completeness accounting; split oversized source/tests by responsibility; reran direct validator/evaluator/baseline drivers | success | Validator 17 checks, evaluator 6 checks and baseline 17 checks passed |
| 2026-12-17 | Clean configure/build/CTest with workspace-local CMake/Ninja environment | success | `100% tests passed, 0 tests failed out of 5`; total reported CTest time 0.32 s |
| 2026-12-17 | Extended evaluator detail API test-first; clean rebuilt under `/tmp/opencode/ee03-metrics-build` | success | Per-node/scenario CPU, node RAM, link/scenario traffic, edge demand/inter-node/hop-volume and scenario headroom tests pass; CTest 5/5 in 0.33 s and direct drivers 17/17/17 |

## Technical decisions and alternatives
- Cost components are integer ppm and compared in a fixed lexicographic sequence: worst CPU, worst RAM, worst link, aggregate routed link-byte volume. No hidden weights were introduced.
- Structurally valid but infeasible mappings retain a diagnostic cost; candidate algorithms accept an incumbent only when `validate_mapping` reports feasible.
- Detailed metrics retain raw capacity units and ppm normalization. Overflow saturates the raw field and sets an explicit flag; dependent signed headroom optionals are `UNKNOWN`. Zero-capacity normalized headroom is also `UNKNOWN`, while the existing zero-load objective convention remains unchanged.
- Greedy routing deliberately selects one canonical shortest simple directed path. Alternate route search is left to the tiny exhaustive oracle; therefore greedy failure is explicitly not global infeasibility.
- Exhaustive enumeration covers function `allowed_nodes` products and all simple directed paths only. Search limits are caller-provided global assignment and route-combination caps. A route-cap fix now reports assignment completeness independently when the complete assignment set was reached.
- The objective was documented rather than changed after audit: aggregate traffic counts each hop and divides by all modeled scenario-link capacity. It is suitable only for same-topology comparisons unless components are interpreted separately.

## Problems and failed attempts
- The first shared eight-function test fixture violated the existing model contract because its 1 ms deadline exceeded a 0.5 ms burst period. Runtime issue reports identified `InvalidFunction`; the fixture deadline was corrected to 0.5 ms without changing validator semantics.
- The first route-cap implementation set both completeness flags false. A one-assignment/two-route failing test isolated the defect; only route completeness is now false when that assignment set was fully reached.
- C++ LSP diagnostics were requested for changed files but could not run because `clangd` is not installed and installation was previously declined. Strict `-Wall -Wextra -Werror -pedantic` compilation passed instead.

## Verification
- Clean commands from `common-platform/`:
  - `TOOLS_ROOT="$(realpath ../../../..)/.tools/root/usr"; PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" cmake -S . -B /tmp/opencode/ee03-metrics-build -G Ninja`
  - same environment prefix with `cmake --build /tmp/opencode/ee03-metrics-build`
  - same environment prefix with `ctest --test-dir /tmp/opencode/ee03-metrics-build --output-on-failure`
- CTest: 5/5 passed (`workload_tests`, `workload_contract_tests`, `mapping_validator_tests`, `mapping_evaluator_tests`, `mapping_baseline_tests`).
- Direct API drivers passed 17 validator, 17 evaluator and 17 baseline checks.
- Test coverage includes fixed/rounded/saturated ppm arithmetic, explicit lexicographic order, validator authority, deterministic greedy ties, alternate directed routes, assignment and route caps, complete tiny-oracle infeasibility, and shared synthetic eight-function Distributed/Domain/Zonal-style fixtures.
- No performance benchmark, solver run, physical network test, integrated vECU run or AGX cost calibration was performed.

## Results and limitations
- Public APIs and independently executable evaluator/baseline test targets now exist.
- The eight-function fixtures are in-memory test fixtures with forced one-node affinities; they verify equivalent logical IDs and feasibility, not optimizer quality or architecture superiority.
- Simple path generation is eager and may be exponential before the route-combination cap. The oracle is only for tiny instances.
- Greedy does not backtrack placement or try alternate routes; its no-candidate status carries no global claim.
- No MILP/CP-SAT solver, JSON fixture loader, protocol overhead, schedulability proof, calibrated values or performance evidence is included.

## Handoff and sync
- Review the local diff and public API semantics, especially the AI-proposed objective order and diagnostic cost for infeasible mappings.
- Local state is NOT_SYNCED. No commit, push, merge or PR update was performed by this session.
- If accepted, the lead decides commit structure and publication to PR #6 or a successor branch. Do not describe the host correctness tests as an optimization result.
