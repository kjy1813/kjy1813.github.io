# CFGR Prototype Functional Evidence

Status: `PROTOTYPE`, 2026-12-30. This is a small host-only synthetic functional
check. It is separate from the E/E `four_incremental` and Local holdout study.

## Scope

The opt-in `cfgr_conflict_guided_reallocation` API ranks function and node
alternatives from the seed's validation issues, adds route-candidate dependency
to function ranking, and evaluates every visited route candidate with the
existing `mapping_from_solver_indices` validator/objective path. It does not
modify `scenario_aware_local_search`, `four_incremental`, the evaluator, or any
SDV/service/security path.

The prototype is intentionally limited to one-function reallocation neighbors.
It does not implement the proposal's `k`-function pending set, dynamic
reranking, or multi-function exact reassignment. Those remain unmeasured and
out of scope for this functional milestone. A seed assignment with no
compatible route returns `NoRouteCandidate` without exploring node moves;
the prototype therefore does not repair that class of route-less seed.

## Changed files

- `common-platform/include/ee/mapping_solver.hpp`: public CFGR limits, status,
  result, and function declaration.
- `common-platform/src/mapping_solver_cfgr.cpp`: bounded conflict-guided
  ordering and full-validation prototype.
- `common-platform/tests/mapping_cfgr_tests.cpp`: fresh two-function separation
  fixture and baseline comparison checks.
- `common-platform/CMakeLists.txt`: library source and focused CTest target.

## Functional evidence

An initial direct compilation used the following commands; the project-local
CMake toolchain was subsequently located and used for the focused CTest:

```text
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I include -I src \
  -c src/mapping_solver_cfgr.cpp -o /tmp/mapping_solver_cfgr.o
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I include -I src \
  -c tests/mapping_cfgr_tests.cpp -o /tmp/mapping_cfgr_tests.o
g++ /tmp/mapping_cfgr_tests.o /tmp/mapping_solver_cfgr.o \
  build-cycle-trap/libee_mapping_validator.a -o /tmp/mapping_cfgr_tests
/tmp/mapping_cfgr_tests
```

Observed: 10/10 direct checks passed. The synthetic seed violated `SeparateNode`; CFGR
ranked the implicated function first, found a feasible repaired candidate,
repeated the same ordering and counters deterministically, stayed within the
neighbor and route caps, reported `SearchLimitReached` with zero route budget,
evaluated both seed route alternatives, attributed colliding IDs by issue kind,
favored non-overloaded nodes, counted a route-less multi-edge assignment once,
and left Local and four_incremental baseline calls feasible on the same input.
The project-local CTest suite subsequently passed 83/83, including the CFGR
test and the existing Local and four-function tests. The first attempt to run
the local CTest binary lacked its shared-library path; a process-local library
path resolved that environment issue without installing or changing system tools.

## Measured versus unknown

The separate profile-on diagnostic remains the bottleneck evidence: it locates
candidate move traversal and nested evaluation costs, but it does not establish
causality or CFGR benefit. This prototype therefore addresses ordering
functionality, not the diagnostic's timing question.

Measured here: compilation with strict warnings, end-to-end prototype execution,
deterministic ordering, validator-feasible result, alternate seed-route
selection, seed-inclusive route counters, explicit zero-budget status,
collision-safe issue attribution, overloaded-node avoidance, and baseline
functional feasibility.

Not measured or claimed: runtime speedup, candidate-cost reduction, objective
superiority, p95/p99 behavior, global optimality, production suitability,
generalization, or any SDV result. No performance experiment or SDV run was
performed.
