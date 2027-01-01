from __future__ import annotations

from dataclasses import dataclass
from math import inf
from typing import assert_never

from mapping_milp_model import MappingMilpModel, RelationKind


CPU_SCALE = 1_000_000


@dataclass(frozen=True, slots=True)
class VariableLayout:
    assignments: tuple[tuple[int, ...], ...]
    routes: tuple[tuple[int, ...], ...]
    peaks: tuple[int, ...]
    worst: int
    count: int


@dataclass(frozen=True, slots=True)
class ConstraintData:
    upper_bounds: tuple[int, ...]
    rows: tuple[tuple[int, ...], ...]
    lower: tuple[float, ...]
    upper: tuple[float, ...]


def ceil_divide(numerator: int, denominator: int) -> int:
    return numerator // denominator + int(numerator % denominator != 0)


def traffic(model: MappingMilpModel, edge_index: int,
            scenario_index: int) -> int:
    edge = model.edges[edge_index]
    numerator, denominator = edge.rates[scenario_index]
    return ceil_divide(edge.payload_bytes * numerator, denominator)


def make_layout(model: MappingMilpModel) -> VariableLayout:
    next_variable = 0
    assignments: list[tuple[int, ...]] = []
    for _function in model.functions:
        assignments.append(tuple(range(next_variable,
                                       next_variable + len(model.nodes))))
        next_variable += len(model.nodes)
    routes: list[tuple[int, ...]] = []
    for candidates in model.route_candidates:
        routes.append(tuple(range(next_variable,
                                  next_variable + len(candidates))))
        next_variable += len(candidates)
    peaks = tuple(range(next_variable, next_variable + len(model.scenarios)))
    next_variable += len(model.scenarios)
    return VariableLayout(tuple(assignments), tuple(routes), peaks,
                          next_variable, next_variable + 1)


def _assignment_upper(model: MappingMilpModel, function_index: int,
                      node_index: int) -> int:
    function = model.functions[function_index]
    node = model.nodes[node_index]
    if node_index not in function.allowed_nodes:
        return 0
    if any(required not in node.interfaces
           for required in function.required_interfaces):
        return 0
    if function.io_zone and function.io_zone not in node.io_zones:
        return 0
    for scenario_index in range(len(model.scenarios)):
        execution = function.execution[scenario_index][node_index]
        if execution is None or execution > function.deadline:
            return 0
    return 1


class ConstraintBuilder:
    def __init__(self, model: MappingMilpModel, layout: VariableLayout) -> None:
        self.model = model
        self.layout = layout
        self.upper_bounds = [1] * layout.count
        self.rows: list[list[int]] = []
        self.lower: list[float] = []
        self.upper: list[float] = []
        for function_index in range(len(model.functions)):
            for node_index in range(len(model.nodes)):
                variable = layout.assignments[function_index][node_index]
                self.upper_bounds[variable] = _assignment_upper(
                    model, function_index, node_index)
        for peak in layout.peaks:
            self.upper_bounds[peak] = CPU_SCALE
        self.upper_bounds[layout.worst] = CPU_SCALE

    def add(self, coefficients: dict[int, int],
            bounds: tuple[float, float]) -> None:
        row = [0] * self.layout.count
        for variable, coefficient in coefficients.items():
            row[variable] += coefficient
        self.rows.append(row)
        self.lower.append(bounds[0])
        self.upper.append(bounds[1])

    def add_assignments_memory(self) -> None:
        for variables in self.layout.assignments:
            self.add({variable: 1 for variable in variables}, (1.0, 1.0))
        for node_index, node in enumerate(self.model.nodes):
            self.add({
                self.layout.assignments[function_index][node_index]: function.memory
                for function_index, function in enumerate(self.model.functions)
            }, (-inf, float(node.memory_capacity)))

    def add_cpu_peaks(self) -> None:
        for scenario_index in range(len(self.model.scenarios)):
            for node_index, node in enumerate(self.model.nodes):
                coefficients: dict[int, int] = {}
                for function_index, function in enumerate(self.model.functions):
                    execution = function.execution[scenario_index][node_index]
                    if execution is None:
                        continue
                    variable = self.layout.assignments[function_index][node_index]
                    coefficients[variable] = ceil_divide(
                        execution * CPU_SCALE, function.periods[scenario_index])
                self.add(coefficients, (-inf, float(node.cpu_capacity)))
                peak = {variable: demand * CPU_SCALE
                        for variable, demand in coefficients.items()}
                peak[self.layout.peaks[scenario_index]] = -node.cpu_capacity
                self.add(peak, (-inf, 0.0))

    def add_routes_links(self) -> None:
        for edge_index, edge in enumerate(self.model.edges):
            variables = self.layout.routes[edge_index]
            self.add({variable: 1 for variable in variables}, (1.0, 1.0))
            for node_index in range(len(self.model.nodes)):
                source = {
                    self.layout.assignments[edge.source_function][node_index]: -1
                }
                destination = {
                    self.layout.assignments[edge.destination_function][node_index]: -1
                }
                for candidate_index, candidate in enumerate(
                        self.model.route_candidates[edge_index]):
                    variable = variables[candidate_index]
                    if candidate.source_node == node_index:
                        source[variable] = 1
                    if candidate.destination_node == node_index:
                        destination[variable] = 1
                self.add(source, (0.0, 0.0))
                self.add(destination, (0.0, 0.0))
        for scenario_index in range(len(self.model.scenarios)):
            for link_index, link in enumerate(self.model.links):
                coefficients: dict[int, int] = {}
                for edge_index, candidates in enumerate(
                        self.model.route_candidates):
                    edge_traffic = traffic(self.model, edge_index, scenario_index)
                    for candidate_index, candidate in enumerate(candidates):
                        if link_index in candidate.links:
                            variable = self.layout.routes[edge_index][candidate_index]
                            coefficients[variable] = edge_traffic
                self.add(coefficients, (-inf, float(link.capacity)))

    def add_relations(self) -> None:
        for relation in self.model.relations:
            match relation.kind:
                case RelationKind.COLOCATE:
                    first = relation.functions[0]
                    for member in relation.functions[1:]:
                        for node_index in range(len(self.model.nodes)):
                            self.add({
                                self.layout.assignments[member][node_index]: 1,
                                self.layout.assignments[first][node_index]: -1,
                            }, (0.0, 0.0))
                case RelationKind.SEPARATE:
                    for node_index in range(len(self.model.nodes)):
                        self.add({
                            self.layout.assignments[member][node_index]: 1
                            for member in relation.functions
                        }, (-inf, 1.0))
                case RelationKind.FAILURE_DOMAIN:
                    for domain in {node.failure_domain for node in self.model.nodes}:
                        variables = {
                            self.layout.assignments[member][node_index]: 1
                            for member in relation.functions
                            for node_index, node in enumerate(self.model.nodes)
                            if node.failure_domain == domain
                        }
                        if domain:
                            self.add(variables, (-inf, 1.0))
                        else:
                            for variable in variables:
                                self.upper_bounds[variable] = 0
                case unreachable:
                    assert_never(unreachable)

    def build(self) -> ConstraintData:
        self.add_assignments_memory()
        self.add_cpu_peaks()
        self.add_routes_links()
        self.add_relations()
        for peak in self.layout.peaks:
            self.add({peak: 1, self.layout.worst: -1}, (-inf, 0.0))
        return ConstraintData(
            tuple(self.upper_bounds),
            tuple(tuple(row) for row in self.rows),
            tuple(self.lower),
            tuple(self.upper),
        )


def build_constraints(model: MappingMilpModel,
                      layout: VariableLayout) -> ConstraintData:
    return ConstraintBuilder(model, layout).build()
