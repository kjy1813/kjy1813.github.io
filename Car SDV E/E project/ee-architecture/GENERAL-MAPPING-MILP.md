# R-04 finite-route MappingProblem MILP adapter

Status: AI-proposed host-correctness solver baseline for review. It is not an owner-frozen experiment objective, a scalable optimizer result, a full routing-space proof, calibrated AGX evidence, or an architecture conclusion.

## Boundary and data flow

`common-platform/include/ee/mapping_solver.hpp` accepts an arbitrary small typed `MappingProblem`, one ordered finite route-candidate set per dependency edge, and an explicit objective configuration. Each route candidate names one source-node index, destination-node index and simple directed link-ID path. Omitting a route for an endpoint pair makes that pair unavailable to this solver call. It does not mean that no route exists in the topology.

`write_mapping_solver_json` serializes a validator-checked typed model to an index-based solver record. Python parses that record into frozen typed values, builds the MILP, and returns only node and route-candidate indices. `mapping_solver_bridge --validate-candidate` reconstructs the `FunctionMapping`, calls the unchanged `validate_mapping`, and computes the exact objective in C++. A SciPy incumbent is never accepted from floating output alone.

The bridge does not add a C++ JSON parser or a general external model loader. A C++ caller owns the typed `MappingProblem`; the included fixture provider is only a runnable example of the generic API.

## Hard constraints

The MILP represents the same supported hard rules as the validator:

- exactly one allowed node per function;
- required interface and I/O-zone affinity;
- execution cost no greater than the function deadline;
- scenario CPU and node RAM capacity;
- node colocation, node separation and failure-domain separation;
- exactly one explicit endpoint-compatible candidate route per edge;
- directed route/link incidence and scenario link capacity.

The C++ input gate first uses the real model validator, then rejects malformed, duplicate or endpoint-incompatible route candidates. Candidate paths must be simple directed paths; colocated candidates are empty. No constraint is silently dropped. Protocol overhead, latency, response-time schedulability and physical failure independence remain unsupported.

## Exact rounding and objective

For scenario `s`, function CPU demand is the existing integer value

`ceil(execution_ns_per_job * 1,000,000 / period_ns)` microcores.

Edge traffic is

`ceil(payload_bytes * messages_numerator / messages_denominator)` bytes/s.

The scenario CPU peak `P[s]` is the maximum node load normalized with exact ceiling to ppm. `R[s]` is hop-counted routed payload bytes/s, so a two-link route contributes traffic twice. Let positive scenario weights be `q[s]`, `Q=sum(q)`, explicit scales be `C` ppm and `T` bytes/s, and caller weights be `a` for CPU and `b` for traffic.

- nominal numerator: `a * sum(q[s] * P[s]) * T + b * sum(q[s] * R[s]) * C`
- robust numerator: `a * Q * max(P[s]) * T + b * sum(q[s] * R[s]) * C`
- common denominator: `Q * C * T`

The Python MILP divides all integer objective coefficients by their greatest common divisor for conditioning and reports that divisor. C++ reports the unreduced exact rational value. Every hard-constraint coefficient must remain exactly representable as an IEEE-754 integer (`<= 2^53`), and every intermediate used by C++ objective evaluation, including disabled-weight branches and `Q*C*T`, must fit `uint64_t`; otherwise the adapter returns `unsupported_numeric_range` before solving. A zero objective weight never weakens these numeric preconditions.

The older `MappingCost` comparator is unchanged: worst CPU, worst RAM, worst link, then aggregate routed traffic in fixed lexicographic order. The new weighted objectives are separate APIs and do not alter existing greedy or exhaustive behavior.

## Status and proof scope

SciPy 1.11.4 statuses are retained as `0=optimal`, `1=limit`, `2=infeasible`, `3=unbounded`, and `4/other=unknown`. Output preserves the configured time limit and relative-gap target, SciPy status/message, incumbent presence, scalar objective, `mip_dual_bound` and `mip_gap` independently. Missing or non-finite solver fields remain `null`; they are not inferred.

A status-1 result may contain a validator-feasible incumbent and still remains `limit`. Status 2 means only infeasible within the supplied endpoint-route candidate sets and only when no contradictory incumbent is present. Status 0 is exact within those sets only when C++ revalidation succeeds, SciPy reports `mip_gap == 0.0`, and the reduced SciPy objective exactly equals the independently computed C++ numerator divided by the reported GCD. A positive gap with the same objective is `gap_qualified_feasible`; a missing/mismatched proof input is `feasible_unproven`; status 0 without a valid incumbent or status 2 with one is `inconsistent_solver_result`. No numerical tolerance is used to upgrade objective agreement into proof. Every record emits `candidate_scope=finite_endpoint_route_candidates` and `global_claim=false`. The deterministic C++ oracle has explicit assignment/route caps; cap exhaustion is `search_limit_reached`, never infeasibility, and numeric evaluation failure is `unsupported_numeric_range`.

Binary/index decoding uses a `1e-6` integrality check only to reconstruct discrete indices from SciPy's floating result vector. All feasibility, integer rounding and reported objective values are recomputed in C++.

## Commands

Normal C++ tests do not import SciPy. Enable the optional installed-SciPy integration without installing dependencies:

```sh
TOOLS_ROOT="$(realpath ../../../..)/.tools/root/usr"
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  cmake -S . -B /tmp/zonal-sdv-r04-build -G Ninja -DZONALSDV_ENABLE_SCIPY_MILP_TESTS=ON
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  cmake --build /tmp/zonal-sdv-r04-build
PATH="$TOOLS_ROOT/bin:$PATH" LD_LIBRARY_PATH="$TOOLS_ROOT/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  ctest --test-dir /tmp/zonal-sdv-r04-build --output-on-failure
```

Direct nominal solve with exact small-oracle comparison:

```sh
python3 tools/mapping_milp.py \
  --provider /tmp/zonal-sdv-r04-build/mapping_solver_bridge \
  --fixture tradeoff --objective nominal --compare-oracle
```

The runnable fixtures cover opposite nominal/robust choices on a three-node directed topology, fractional rates and alternate routes; a separate interface/I/O, CPU/RAM, colocation/separation/failure-domain fixture; a hard-infeasible fixture; finite-oracle caps; solver unavailability; synthetic status-1 incumbent preservation; status/gap/incumbent inconsistencies; objective mismatch; disabled-weight overflow; denominator overflow; and hard coefficients above `2^53`. These are correctness cases, not a solver performance benchmark.
