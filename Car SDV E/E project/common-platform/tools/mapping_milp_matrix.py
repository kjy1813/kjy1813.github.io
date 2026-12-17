from __future__ import annotations

from dataclasses import dataclass
from math import gcd
from typing import assert_never

from mapping_milp_constraints import (
    VariableLayout,
    build_constraints,
    make_layout,
    traffic,
)
from mapping_milp_model import MappingMilpModel, ObjectiveKind


@dataclass(frozen=True, slots=True)
class BuiltMilp:
    objective: tuple[int, ...]
    integrality: tuple[int, ...]
    lower_bounds: tuple[int, ...]
    upper_bounds: tuple[int, ...]
    rows: tuple[tuple[int, ...], ...]
    row_lower: tuple[float, ...]
    row_upper: tuple[float, ...]
    assignment_variables: tuple[tuple[int, ...], ...]
    route_variables: tuple[tuple[int, ...], ...]
    objective_divisor: int

    @property
    def variable_count(self) -> int:
        return len(self.objective)


def _cpu_objective(model: MappingMilpModel, layout: VariableLayout,
                   coefficients: list[int]) -> None:
    weight_sum = sum(model.objective.scenario_weights)
    match model.objective.kind:
        case ObjectiveKind.NOMINAL:
            for scenario_index, peak in enumerate(layout.peaks):
                coefficients[peak] = (
                    model.objective.cpu_weight
                    * model.objective.scenario_weights[scenario_index]
                    * model.objective.traffic_scale
                )
        case ObjectiveKind.ROBUST:
            coefficients[layout.worst] = (
                model.objective.cpu_weight * weight_sum
                * model.objective.traffic_scale
            )
        case unreachable:
            assert_never(unreachable)


def _objective(model: MappingMilpModel,
               layout: VariableLayout) -> tuple[list[int], int]:
    coefficients = [0] * layout.count
    _cpu_objective(model, layout, coefficients)
    for edge_index, candidates in enumerate(model.route_candidates):
        for candidate_index, candidate in enumerate(candidates):
            weighted_traffic = sum(
                model.objective.scenario_weights[scenario_index]
                * traffic(model, edge_index, scenario_index)
                * len(candidate.links)
                for scenario_index in range(len(model.scenarios))
            )
            variable = layout.routes[edge_index][candidate_index]
            coefficients[variable] = (
                model.objective.traffic_weight * model.objective.cpu_scale
                * weighted_traffic
            )
    divisor = 0
    for coefficient in coefficients:
        divisor = gcd(divisor, coefficient)
    divisor = max(divisor, 1)
    return [coefficient // divisor for coefficient in coefficients], divisor


def build_milp(model: MappingMilpModel) -> BuiltMilp:
    layout = make_layout(model)
    constraints = build_constraints(model, layout)
    objective, divisor = _objective(model, layout)
    return BuiltMilp(
        tuple(objective),
        (1,) * layout.count,
        (0,) * layout.count,
        constraints.upper_bounds,
        constraints.rows,
        constraints.lower,
        constraints.upper,
        layout.assignments,
        layout.routes,
        divisor,
    )
