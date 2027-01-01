#!/usr/bin/env python3
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==1.26.4", "scipy==1.11.4"]
# ///

# How to run with the optional packages already installed:
#   python3 mapping_objective_milp.py --objective nominal \
#     --cpp-validator /path/to/mapping_objective_fixture

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import subprocess
import sys
from enum import StrEnum
from typing import Final, assert_never


FIXTURE_ID: Final = "objective-isolation-a-b-x-v1"
CAPACITY: Final = 1_000_000
SCENARIO_COUNT: Final = 3
X_ECU2_INDEX: Final = 5
Z_START: Final = 6
W_INDEX: Final = 9
DEMANDS: Final = ((500_000, 450_000, 200_000),
                  (200_000, 250_000, 600_000),
                  (200_000, 200_000, 300_000))


class Objective(StrEnum):
    NOMINAL = "nominal"
    ROBUST = "robust"


class SolveStatus(StrEnum):
    OPTIMAL = "optimal"
    LIMIT = "limit"
    INFEASIBLE = "infeasible"
    UNBOUNDED = "unbounded"
    UNKNOWN = "unknown"
    SOLVER_UNAVAILABLE = "solver_unavailable"
    INVALID_CANDIDATE = "invalid_candidate"


@dataclass(frozen=True, slots=True)
class Config:
    objective: Objective
    cpp_validator: Path


@dataclass(frozen=True, slots=True)
class CliInputError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


def classify_scipy_status(status: int) -> SolveStatus:
    return {
        0: SolveStatus.OPTIMAL,
        1: SolveStatus.LIMIT,
        2: SolveStatus.INFEASIBLE,
        3: SolveStatus.UNBOUNDED,
        4: SolveStatus.UNKNOWN,
    }.get(status, SolveStatus.UNKNOWN)


def exit_code(status: SolveStatus) -> int:
    match status:
        case SolveStatus.OPTIMAL:
            return 0
        case SolveStatus.SOLVER_UNAVAILABLE:
            return 77
        case (
            SolveStatus.LIMIT
            | SolveStatus.INFEASIBLE
            | SolveStatus.UNBOUNDED
            | SolveStatus.UNKNOWN
            | SolveStatus.INVALID_CANDIDATE
        ):
            return 1
        case unreachable:
            assert_never(unreachable)


def parse(argv: list[str]) -> Config:
    objective: Objective | None = None
    validator: Path | None = None
    index = 0
    while index < len(argv):
        option = argv[index]
        if index + 1 >= len(argv):
            raise CliInputError(detail=f"{option} requires a value")
        value = argv[index + 1]
        if option == "--objective":
            try:
                objective = Objective(value)
            except ValueError as error:
                raise CliInputError(detail="unknown objective") from error
        elif option == "--cpp-validator":
            validator = Path(value)
        else:
            raise CliInputError(detail=f"unknown option: {option}")
        index += 2
    if objective is None or validator is None:
        raise CliInputError(
            detail="--objective and --cpp-validator are both required"
        )
    return Config(objective=objective, cpp_validator=validator)


def objective_coefficients(objective: Objective) -> list[float]:
    coefficients = [0.0] * (W_INDEX + 1)
    coefficients[X_ECU2_INDEX] = 1.0
    match objective:
        case Objective.NOMINAL:
            coefficients[Z_START:W_INDEX] = [2.0 * (CAPACITY + 1)] * SCENARIO_COUNT
            coefficients[W_INDEX] = 2.0
        case Objective.ROBUST:
            coefficients[Z_START:W_INDEX] = [2.0] * SCENARIO_COUNT
            coefficients[W_INDEX] = 2.0 * (SCENARIO_COUNT * CAPACITY + 1)
        case unreachable:
            assert_never(unreachable)
    return coefficients


def expected_metrics(x_node: str) -> tuple[list[int], int, int]:
    x_on_ecu1 = x_node == "ecu-1"
    peaks = [
        max(DEMANDS[0][scenario] + (DEMANDS[2][scenario] if x_on_ecu1 else 0),
            DEMANDS[1][scenario] + (0 if x_on_ecu1 else DEMANDS[2][scenario]))
        for scenario in range(SCENARIO_COUNT)
    ]
    return peaks, sum(peaks), max(peaks)


def solve(config: Config) -> SolveStatus:
    try:
        import numpy as np
        import scipy
        from scipy.optimize import Bounds, LinearConstraint, milp
    except ModuleNotFoundError as error:
        print(json.dumps({
            "schema_version": 1,
            "fixture": FIXTURE_ID,
            "solve_status": SolveStatus.SOLVER_UNAVAILABLE,
            "missing_module": error.name,
        }, separators=(",", ":")))
        return SolveStatus.SOLVER_UNAVAILABLE

    rows: list[list[float]] = []
    lower: list[float] = []
    upper: list[float] = []
    for function in range(3):
        row = [0.0] * (W_INDEX + 1)
        row[function * 2] = 1.0
        row[function * 2 + 1] = 1.0
        rows.append(row)
        lower.append(1.0)
        upper.append(1.0)
    for scenario in range(SCENARIO_COUNT):
        for node in range(2):
            row = [0.0] * (W_INDEX + 1)
            for function in range(3):
                row[function * 2 + node] = float(DEMANDS[function][scenario])
            rows.append(row)
            lower.append(-np.inf)
            upper.append(float(CAPACITY))
            peak_row = row.copy()
            peak_row[Z_START + scenario] = -1.0
            rows.append(peak_row)
            lower.append(-np.inf)
            upper.append(0.0)
        worst_row = [0.0] * (W_INDEX + 1)
        worst_row[Z_START + scenario] = 1.0
        worst_row[W_INDEX] = -1.0
        rows.append(worst_row)
        lower.append(-np.inf)
        upper.append(0.0)

    variable_upper = [1.0, 0.0, 0.0, 1.0, 1.0, 1.0] + [float(CAPACITY)] * 4
    result = milp(
        c=np.array(objective_coefficients(config.objective)),
        integrality=np.array([1] * 6 + [0] * 4),
        bounds=Bounds(np.zeros(W_INDEX + 1), np.array(variable_upper)),
        constraints=LinearConstraint(
            np.array(rows), np.array(lower), np.array(upper)
        ),
    )
    status = classify_scipy_status(int(result.status))
    if status is not SolveStatus.OPTIMAL:
        print(json.dumps({
            "schema_version": 1,
            "fixture": FIXTURE_ID,
            "objective": config.objective,
            "solve_status": status,
            "scipy_status": int(result.status),
            "message": str(result.message),
            "mip_gap": getattr(result, "mip_gap", None),
        }, separators=(",", ":")))
        return status
    if result.x is None:
        record = {"schema_version": 1, "fixture": FIXTURE_ID,
                  "objective": config.objective,
                  "solve_status": SolveStatus.INVALID_CANDIDATE,
                  "scipy_status": int(result.status)}
        print(json.dumps(record, separators=(",", ":")))
        return SolveStatus.INVALID_CANDIDATE

    binary = result.x[:6]
    integral = all(abs(float(value) - round(float(value))) <= 1e-7
                   for value in binary)
    fixed = round(float(binary[0])) == 1 and round(float(binary[3])) == 1
    x_assigned = round(float(binary[4])) + round(float(binary[5])) == 1
    if not integral or not fixed or not x_assigned:
        print(json.dumps({
            "schema_version": 1,
            "fixture": FIXTURE_ID,
            "objective": config.objective,
            "solve_status": SolveStatus.INVALID_CANDIDATE,
            "scipy_status": int(result.status),
            "candidate": [float(value) for value in binary],
        }, separators=(",", ":")))
        return SolveStatus.INVALID_CANDIDATE

    x_node = "ecu-1" if round(float(binary[4])) == 1 else "ecu-2"
    peaks, peak_sum, worst_peak = expected_metrics(x_node)
    try:
        completed = subprocess.run(
            [str(config.cpp_validator), "--candidate-x-node", x_node],
            check=False,
            capture_output=True,
            text=True,
        )
    except OSError as error:
        completed = None
        cpp_record = {"error": str(error)}
    else:
        try:
            cpp_record = json.loads(completed.stdout)
        except json.JSONDecodeError as error:
            cpp_record = {"error": str(error), "stdout": completed.stdout}

    comparison_match = (
        completed is not None
        and completed.returncode == 0
        and cpp_record.get("validation_status") == "feasible"
        and cpp_record.get("scenario_peak_cpu_ppm") == peaks
        and cpp_record.get("nominal_peak_sum_ppm") == peak_sum
        and cpp_record.get("worst_scenario_peak_ppm") == worst_peak
    )
    final_status = SolveStatus.OPTIMAL if comparison_match else SolveStatus.INVALID_CANDIDATE
    print(json.dumps({
        "schema_version": 1,
        "fixture": FIXTURE_ID,
        "scope": "fixed two-node CPU-only objective-isolation fixture",
        "objective": config.objective,
        "solve_status": final_status,
        "scipy_status": int(result.status),
        "solver": "scipy.optimize.milp",
        "scipy_version": scipy.__version__,
        "numpy_version": np.__version__,
        "backend": "bundled HiGHS; exact HiGHS version unknown",
        "mip_gap": getattr(result, "mip_gap", None),
        "solver_objective": float(result.fun),
        "x_node": x_node,
        "scenario_peak_cpu_ppm": peaks,
        "nominal_peak_sum_ppm": peak_sum,
        "nominal_mean_peak_ppm": round(peak_sum / SCENARIO_COUNT, 2),
        "worst_scenario_peak_ppm": worst_peak,
        "cpp_validation_status": cpp_record.get("validation_status"),
        "comparison_match": comparison_match,
    }, separators=(",", ":")))
    return final_status


def main() -> int:
    try:
        config = parse(sys.argv[1:])
    except CliInputError as error:
        print(f"mapping_objective_milp: {error}", file=sys.stderr)
        return 2
    return exit_code(solve(config))


if __name__ == "__main__":
    raise SystemExit(main())
