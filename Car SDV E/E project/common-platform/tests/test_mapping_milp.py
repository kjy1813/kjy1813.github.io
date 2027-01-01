#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys


TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

import mapping_milp  # noqa: E402
from mapping_milp_cli import CliInputError, parse  # noqa: E402
from mapping_milp_model import JsonValue, parse_model  # noqa: E402
from mapping_milp_solver import (  # noqa: E402
    RawSolveResult,
    SolveStatus,
    build_milp,
    classify_scipy_status,
    interpret_result,
)


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def provider_model(provider: Path) -> tuple[str, dict[str, JsonValue]]:
    completed = subprocess.run(
        [str(provider), "--fixture", "tradeoff", "--objective", "robust",
         "--emit-model"],
        check=True,
        capture_output=True,
        text=True,
    )
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.stdout, decoded


def rejects_duplicate(arguments: list[str]) -> bool:
    try:
        parse(arguments)
    except CliInputError as error:
        return "duplicate option" in str(error)
    return False


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_milp.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    text, raw = provider_model(provider)
    model = parse_model(text)
    built = build_milp(model)

    values = [0.0] * built.variable_count
    expected_assignments = (0, 1, 0, 2)
    for function_index, node_index in enumerate(expected_assignments):
        values[built.assignment_variables[function_index][node_index]] = 1.0
    values[built.route_variables[0][0]] = 1.0
    limited = interpret_result(
        built,
        RawSolveResult(
            status=1,
            message="time limit",
            values=tuple(values),
            objective=7.04,
            lower_bound=6.5,
            gap=0.0767045454545454,
        ),
    )
    validate = subprocess.run(
        [str(provider), "--fixture", "tradeoff", "--objective", "robust",
         "--validate-candidate",
         *[item for node in limited.incumbent.assignment_node_indices
           for item in ("--assignment-node", str(node))],
         *[item for route in limited.incumbent.route_candidate_indices
           for item in ("--route-candidate", str(route))]],
        check=False,
        capture_output=True,
        text=True,
    )
    validation = json.loads(validate.stdout)
    exact = interpret_result(
        built,
        RawSolveResult(
            status=0,
            message="optimal",
            values=tuple(values),
            objective=704_000.0,
            lower_bound=704_000.0,
            gap=0.0,
        ),
    )
    gap_qualified = interpret_result(
        built,
        RawSolveResult(
            status=0,
            message="optimal within requested gap",
            values=tuple(values),
            objective=704_000.0,
            lower_bound=700_000.0,
            gap=0.01,
        ),
    )
    missing_incumbent = interpret_result(
        built,
        RawSolveResult(0, "optimal", None, None, None, 0.0),
    )
    contradictory_infeasible = interpret_result(
        built,
        RawSolveResult(2, "infeasible", tuple(values), None, None, None),
    )
    objective_matches = mapping_milp._solver_objective_matches_cpp(
        exact.raw.objective, built.objective_divisor, validation)
    exact_classification = mapping_milp._classify_result(
        exact, True, objective_matches)
    gap_classification = mapping_milp._classify_result(
        gap_qualified, True, objective_matches)
    missing_classification = mapping_milp._classify_result(
        missing_incumbent, False, False)
    contradictory_classification = mapping_milp._classify_result(
        contradictory_infeasible, True, False)
    mismatch_classification = mapping_milp._classify_result(exact, True, False)
    common = [
        "--provider", str(provider), "--fixture", "tradeoff",
        "--objective", "nominal",
    ]
    sized = [
        "--provider", str(provider), "--fixture", "sized",
        "--objective", "nominal", "--functions", "4",
        "--partition", "train", "--seed", "101",
        "--scenario-weight", "1", "--cpu-weight", "10",
        "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
    ]
    no_incumbent_freeze = mapping_milp._freeze_record(
        Path("unused.json"), None, False)
    rejected_source_freeze = mapping_milp._freeze_record(
        Path("unused.json"), limited.incumbent, False)
    checks = [
        check(raw["input_status"] == "ready" and
              raw["scope"] == "finite_endpoint_route_candidates",
              "typed C++ model parses with explicit finite-route scope"),
        check(classify_scipy_status(0) is SolveStatus.OPTIMAL and
              classify_scipy_status(1) is SolveStatus.LIMIT and
              classify_scipy_status(2) is SolveStatus.INFEASIBLE and
              classify_scipy_status(3) is SolveStatus.UNBOUNDED and
              classify_scipy_status(4) is SolveStatus.UNKNOWN,
              "SciPy statuses preserve official meanings"),
        check(limited.status is SolveStatus.LIMIT and
              limited.incumbent is not None and
              limited.raw.lower_bound == 6.5 and
              limited.raw.gap == 0.0767045454545454,
              "limit status retains incumbent, lower bound, and gap separately"),
        check(validate.returncode == 0 and
              validation["candidate_status"] == "feasible" and
              validation["validation_status"] == "feasible" and
              validation["objective_numerator"] == 2_112_000_000,
              "limited incumbent round-trips through actual C++ validator"),
        check(built.objective_divisor > 0 and built.variable_count == len(values),
              "MILP uses explicit exact integer objective scaling"),
        check(exact_classification.result_status ==
              "optimal_within_candidate_routes" and
              exact_classification.exact_optimality_proven and
              not exact_classification.gap_qualified,
              "zero gap and exact C++ objective match prove candidate-route optimality"),
        check(gap_classification.result_status == "gap_qualified_feasible" and
              not gap_classification.exact_optimality_proven and
              gap_classification.gap_qualified,
              "positive gap remains gap-qualified rather than exact optimal"),
        check(missing_classification.result_status ==
              "inconsistent_solver_result" and
              not missing_classification.exact_optimality_proven,
              "status zero without an incumbent is inconsistent"),
        check(contradictory_classification.result_status ==
              "inconsistent_solver_result" and
              not contradictory_classification.candidate_scope_infeasible,
              "infeasible status with a feasible incumbent is inconsistent"),
        check(mismatch_classification.result_status == "feasible_unproven" and
              not mismatch_classification.exact_optimality_proven,
              "objective mismatch leaves a status-zero incumbent unproven"),
        check(rejects_duplicate([
            *common, "--provider", str(provider),
        ]) and rejects_duplicate([
            *common, "--compare-oracle", "--compare-oracle",
        ]) and rejects_duplicate([
            *sized, "--partition", "validation",
        ]) and rejects_duplicate([
            *sized, "--freeze-candidate", "one.json",
            "--freeze-candidate", "two.json",
        ]), "Python CLI rejects duplicate singleton options"),
        check(no_incumbent_freeze == {
            "status": "not_run", "reason": "no_incumbent",
         } and rejected_source_freeze == {
            "status": "not_run", "reason": "source_candidate_rejected",
         }, "freeze is not run without a C++-validated source candidate"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
