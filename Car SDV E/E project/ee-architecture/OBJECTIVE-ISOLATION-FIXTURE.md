# R-03 nominal/robust objective-isolation fixture

Status: synthetic host-correctness fixture for review. It remains a fixed regression independent of the later [general finite-route adapter](GENERAL-MAPPING-MILP.md); it is not itself a general solver, calibrated workload, topology study, performance benchmark, or architecture conclusion.

## Fixed model

`objective-isolation-a-b-x-v1` has three functions, two equal nodes and three scenarios. A is fixed to ECU1, B is fixed to ECU2, and X may use either node. Each node has `1,000,000` microcores. Every period and relative deadline is `1,000,000 ns`, so the execution-cost values below produce the same integer microcore demands under the CP-02 ceiling formula and every execution cost is within its deadline.

| Function | Allowed node | Scenario 1 | Scenario 2 | Scenario 3 |
|---|---|---:|---:|---:|
| A | ECU1 | 500,000 | 450,000 | 200,000 |
| B | ECU2 | 200,000 | 250,000 | 600,000 |
| X | ECU1 or ECU2 | 200,000 | 200,000 | 300,000 |

Function RAM is zero and each node has a positive one-byte model capacity, so RAM is inactive. The graph has no dependency edges or links, hence communication demand and cost are both zero. Every allowed function/node/scenario tuple has an explicit CPU cost.

## Objectives and exact enumeration

`evaluate_mapping` in `mapping_objective_fixture.hpp` is a separately named fixture evaluator. It first calls the unchanged C++ `validate_mapping`, rejects invalid or infeasible candidates without an objective, and then independently computes each scenario's peak node CPU utilization in integer ppm.

- Nominal target: minimize the exact sum of scenario peaks. This is equivalent to the mean because all three scenarios have equal weight. Tie-break by lower worst scenario peak, then retain the first mapping in canonical allowed-node order.
- Robust target: minimize the worst scenario peak. Tie-break by lower scenario-peak sum, then retain the first mapping in canonical allowed-node order.

The fixture enumerator has no search cap and visits the complete two-element Cartesian assignment space. It is independent of the existing bounded `exhaustive_mapping_oracle`, `evaluate_mapping_cost`, and `mapping_cost_less`; those APIs and their four-part lexicographic semantics are unchanged.

| Objective | Selected X node | Scenario peaks (ppm) | Sum (ppm) | Mean (ppm) | Worst (ppm) |
|---|---|---|---:|---:|---:|
| Nominal mean peak | ECU2 | `[500000, 450000, 900000]` | 1,850,000 | 616,666.67 | 900,000 |
| Robust worst peak | ECU1 | `[700000, 650000, 600000]` | 1,950,000 | 650,000.00 | 700,000 |

## Optional SciPy MILP cross-check

`tests/mapping_objective_milp.py` models six binary placement decisions `x[f,node]`, exact-one assignment constraints, disallowed-node upper bounds, all six scenario/node CPU-capacity constraints, three scenario-peak variables and one worst-peak variable. Deadline validity is a fixed fixture invariant; zero RAM and zero communication add no active decision constraint. The scalar solver objective is only an exact lexicographic encoding of the target, secondary objective and ECU1-first tertiary tie-break. Reported peak metrics are recomputed independently rather than inferred from that scalar.

An optimal SciPy candidate is accepted only after `mapping_objective_fixture --candidate-x-node ...` maps it into the actual C++ model and `validate_mapping` returns `Feasible`. SciPy status `0` is reported as optimal only after that cross-check. Status `1` is `limit`, `2` is `infeasible`, `3` is `unbounded`, and `4` or any unrecognized code is `unknown`; unknown is never relabeled infeasible. Missing SciPy reports `solver_unavailable` with exit code 77. Invalid, fractional, missing, validator-rejected, or metric-mismatched candidates report `invalid_candidate`, never optimal.

The comparison is optional and disabled in normal CMake configuration. Enable only when the exact optional environment already exists:

```sh
cmake -S . -B build -DZONALSDV_ENABLE_SCIPY_MILP_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

No package installation or global setting is performed. The observed environment for this fixture used Python 3.12.3, NumPy 1.26.4 and SciPy 1.11.4 on aarch64. SciPy's installed metadata carries the BSD 3-Clause license text. API reference: [SciPy 1.11.4 `scipy.optimize.milp`](https://docs.scipy.org/doc/scipy-1.11.4/reference/generated/scipy.optimize.milp.html). SciPy uses its bundled HiGHS backend for `milp`; the exact HiGHS version in the installed wheel is unknown and is reported as unknown rather than inferred.

## Runnable surfaces and limits

`mapping_objective_fixture` prints JSONL for the complete C++ nominal and robust enumeration. `--candidate-x-node NODE` is the narrow validator bridge used by Python; there is no JSON solver input and no unchecked solver output. The Python script prints solver status, reported MIP gap, versions, candidate, independently recomputed metrics, C++ validation status and comparison result.

This named fixture supports only two-node CPU placement with no edges, routes, separation relations, RAM objective, or communication objective. It must not be cited as full topology, link, routing, affinity, separation, latency, schedulability, or general MILP support.
