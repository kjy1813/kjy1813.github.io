from __future__ import annotations

from dataclasses import dataclass
from enum import StrEnum
from math import isfinite
from time import perf_counter_ns
from typing import assert_never

from mapping_milp_matrix import BuiltMilp, build_milp


INTEGRALITY_TOLERANCE = 1e-6


class SolveStatus(StrEnum):
    OPTIMAL = "optimal"
    LIMIT = "limit"
    INFEASIBLE = "infeasible"
    UNBOUNDED = "unbounded"
    UNKNOWN = "unknown"


@dataclass(frozen=True, slots=True)
class SolverUnavailableError(Exception):
    module_name: str

    def __str__(self) -> str:
        return f"missing optional module: {self.module_name}"


@dataclass(frozen=True, slots=True)
class SolveSettings:
    time_limit_seconds: float | None
    relative_gap: float | None
    end_to_end_deadline_ns: int | None = None


@dataclass(frozen=True, slots=True)
class RawSolveResult:
    status: int
    message: str
    values: tuple[float, ...] | None
    objective: float | None
    lower_bound: float | None
    gap: float | None


@dataclass(frozen=True, slots=True)
class DecodedIncumbent:
    assignment_node_indices: tuple[int, ...]
    route_candidate_indices: tuple[int, ...]


@dataclass(frozen=True, slots=True)
class SolveOutcome:
    status: SolveStatus
    raw: RawSolveResult
    incumbent: DecodedIncumbent | None


@dataclass(frozen=True, slots=True)
class ResultClassification:
    result_status: str
    exact_optimality_proven: bool
    gap_qualified: bool
    candidate_scope_infeasible: bool


def classify_scipy_status(status: int) -> SolveStatus:
    return {
        0: SolveStatus.OPTIMAL,
        1: SolveStatus.LIMIT,
        2: SolveStatus.INFEASIBLE,
        3: SolveStatus.UNBOUNDED,
        4: SolveStatus.UNKNOWN,
    }.get(status, SolveStatus.UNKNOWN)


def _finite(value: float | None) -> float | None:
    return value if value is not None and isfinite(value) else None


def _selected(values: tuple[float, ...], variables: tuple[int, ...]) -> int | None:
    selected: list[int] = []
    for choice_index, variable in enumerate(variables):
        value = values[variable]
        if not isfinite(value) or abs(value - round(value)) > INTEGRALITY_TOLERANCE:
            return None
        if round(value) == 1:
            selected.append(choice_index)
        elif round(value) != 0:
            return None
    return selected[0] if len(selected) == 1 else None


def interpret_result(model: BuiltMilp, raw: RawSolveResult) -> SolveOutcome:
    incumbent: DecodedIncumbent | None = None
    if raw.values is not None and len(raw.values) == model.variable_count:
        assignments = tuple(
            _selected(raw.values, variables)
            for variables in model.assignment_variables
        )
        routes = tuple(
            _selected(raw.values, variables)
            for variables in model.route_variables
        )
        if all(value is not None for value in assignments) and all(
                value is not None for value in routes):
            incumbent = DecodedIncumbent(
                tuple(value for value in assignments if value is not None),
                tuple(value for value in routes if value is not None),
            )
    return SolveOutcome(classify_scipy_status(raw.status), raw, incumbent)


def classify_result(outcome: SolveOutcome, feasible_incumbent: bool,
                    objective_matches: bool) -> ResultClassification:
    match outcome.status:
        case SolveStatus.OPTIMAL:
            if outcome.incumbent is None or not feasible_incumbent:
                return ResultClassification(
                    "inconsistent_solver_result", False, False, False)
            if outcome.raw.gap is None or outcome.raw.gap < 0:
                return ResultClassification(
                    "feasible_unproven", False, False, False)
            if outcome.raw.gap > 0:
                status = ("gap_qualified_feasible" if objective_matches
                          else "feasible_unproven")
                return ResultClassification(
                    status, False, objective_matches, False)
            if objective_matches:
                return ResultClassification(
                    "optimal_within_candidate_routes", True, False, False)
            return ResultClassification("feasible_unproven", False, False,
                                        False)
        case SolveStatus.INFEASIBLE:
            if outcome.incumbent is not None or feasible_incumbent:
                return ResultClassification(
                    "inconsistent_solver_result", False, False, False)
            return ResultClassification("infeasible", False, False, True)
        case SolveStatus.LIMIT | SolveStatus.UNBOUNDED | SolveStatus.UNKNOWN:
            if outcome.incumbent is not None and not feasible_incumbent:
                return ResultClassification(
                    "invalid_candidate", False, False, False)
            return ResultClassification(outcome.status.value, False, False,
                                        False)
        case unreachable:
            assert_never(unreachable)


def solve(model: BuiltMilp, settings: SolveSettings) -> tuple[
        SolveOutcome, str, str]:
    try:
        import numpy as np
        import scipy
        from scipy.optimize import Bounds, LinearConstraint, milp
    except ModuleNotFoundError as error:
        raise SolverUnavailableError(module_name=error.name or "unknown") from error

    options: dict[str, float] = {}
    solver_time_limit = settings.time_limit_seconds
    if settings.end_to_end_deadline_ns is not None:
        remaining_seconds = max(
            (settings.end_to_end_deadline_ns - perf_counter_ns()) /
            1_000_000_000,
            0.0,
        )
        solver_time_limit = (remaining_seconds if solver_time_limit is None
                             else min(solver_time_limit, remaining_seconds))
    if solver_time_limit is not None:
        options["time_limit"] = solver_time_limit
    if settings.relative_gap is not None:
        options["mip_rel_gap"] = settings.relative_gap
    result = milp(
        c=np.array(model.objective, dtype=np.float64),
        integrality=np.array(model.integrality, dtype=np.uint8),
        bounds=Bounds(np.array(model.lower_bounds, dtype=np.float64),
                      np.array(model.upper_bounds, dtype=np.float64)),
        constraints=LinearConstraint(
            np.array(model.rows, dtype=np.float64),
            np.array(model.row_lower, dtype=np.float64),
            np.array(model.row_upper, dtype=np.float64),
        ),
        options=options,
    )
    values = None if result.x is None else tuple(float(value) for value in result.x)
    raw = RawSolveResult(
        int(result.status),
        str(result.message),
        values,
        _finite(None if result.fun is None else float(result.fun)),
        _finite(getattr(result, "mip_dual_bound", None)),
        _finite(getattr(result, "mip_gap", None)),
    )
    return interpret_result(model, raw), scipy.__version__, np.__version__
