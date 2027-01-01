from __future__ import annotations

from dataclasses import dataclass
from enum import StrEnum
import json
from typing import TypeAlias


JsonValue: TypeAlias = (
    None | bool | int | float | str | list["JsonValue"] | dict[str, "JsonValue"]
)


class ObjectiveKind(StrEnum):
    NOMINAL = "nominal_weighted_mean"
    ROBUST = "robust_worst"


class RelationKind(StrEnum):
    COLOCATE = "colocate_node"
    SEPARATE = "separate_node"
    FAILURE_DOMAIN = "separate_failure_domain"


@dataclass(frozen=True, slots=True)
class ModelParseError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class Node:
    identifier: str
    cpu_capacity: int
    memory_capacity: int
    interfaces: tuple[str, ...]
    io_zones: tuple[str, ...]
    failure_domain: str


@dataclass(frozen=True, slots=True)
class Function:
    identifier: str
    deadline: int
    memory: int
    allowed_nodes: tuple[int, ...]
    required_interfaces: tuple[str, ...]
    io_zone: str
    periods: tuple[int, ...]
    execution: tuple[tuple[int | None, ...], ...]


@dataclass(frozen=True, slots=True)
class Edge:
    identifier: str
    source_function: int
    destination_function: int
    payload_bytes: int
    rates: tuple[tuple[int, int], ...]


@dataclass(frozen=True, slots=True)
class Link:
    identifier: str
    source_node: int
    destination_node: int
    capacity: int


@dataclass(frozen=True, slots=True)
class Relation:
    kind: RelationKind
    functions: tuple[int, ...]


@dataclass(frozen=True, slots=True)
class RouteCandidate:
    source_node: int
    destination_node: int
    links: tuple[int, ...]


@dataclass(frozen=True, slots=True)
class Objective:
    kind: ObjectiveKind
    scenario_weights: tuple[int, ...]
    cpu_weight: int
    traffic_weight: int
    cpu_scale: int
    traffic_scale: int


@dataclass(frozen=True, slots=True)
class MappingMilpModel:
    scenarios: tuple[str, ...]
    nodes: tuple[Node, ...]
    functions: tuple[Function, ...]
    edges: tuple[Edge, ...]
    links: tuple[Link, ...]
    relations: tuple[Relation, ...]
    route_candidates: tuple[tuple[RouteCandidate, ...], ...]
    objective: Objective
    maximum_exact_integer: int


def _mapping(value: JsonValue, field: str) -> dict[str, JsonValue]:
    match value:  # noqa: MATCH_OK - boundary parser must reject remaining JSON variants
        case dict() as result:
            return result
        case _:
            raise ModelParseError(detail=f"{field} must be an object")


def _array(value: JsonValue, field: str) -> list[JsonValue]:
    match value:  # noqa: MATCH_OK - boundary parser must reject remaining JSON variants
        case list() as result:
            return result
        case _:
            raise ModelParseError(detail=f"{field} must be an array")


def _string(value: JsonValue, field: str) -> str:
    match value:  # noqa: MATCH_OK - boundary parser must reject remaining JSON variants
        case str() as result:
            return result
        case _:
            raise ModelParseError(detail=f"{field} must be a string")


def _integer(value: JsonValue, field: str) -> int:
    match value:  # noqa: MATCH_OK - boundary parser must reject remaining JSON variants
        case bool():
            raise ModelParseError(detail=f"{field} must be an integer")
        case int() as result if result >= 0:
            return result
        case _:
            raise ModelParseError(detail=f"{field} must be a nonnegative integer")


def _integers(value: JsonValue, field: str) -> tuple[int, ...]:
    return tuple(_integer(item, field) for item in _array(value, field))


def _strings(value: JsonValue, field: str) -> tuple[str, ...]:
    return tuple(_string(item, field) for item in _array(value, field))


def _nodes(raw: dict[str, JsonValue]) -> tuple[Node, ...]:
    result: list[Node] = []
    for value in _array(raw.get("nodes"), "nodes"):
        node = _mapping(value, "node")
        result.append(Node(
            _string(node.get("id"), "node.id"),
            _integer(node.get("cpu_capacity_microcores"), "node.cpu"),
            _integer(node.get("memory_capacity_bytes"), "node.memory"),
            _strings(node.get("supported_interfaces"), "node.interfaces"),
            _strings(node.get("supported_io_zones"), "node.io_zones"),
            _string(node.get("failure_domain_id"), "node.failure_domain"),
        ))
    return tuple(result)


def _execution(value: JsonValue) -> tuple[tuple[int | None, ...], ...]:
    rows: list[tuple[int | None, ...]] = []
    for row_value in _array(value, "function.cpu_execution_ns"):
        row: list[int | None] = []
        for item in _array(row_value, "function.cpu_execution_ns row"):
            row.append(None if item is None else _integer(item, "execution"))
        rows.append(tuple(row))
    return tuple(rows)


def _functions(raw: dict[str, JsonValue]) -> tuple[Function, ...]:
    result: list[Function] = []
    for value in _array(raw.get("functions"), "functions"):
        function = _mapping(value, "function")
        result.append(Function(
            _string(function.get("id"), "function.id"),
            _integer(function.get("relative_deadline_ns"), "function.deadline"),
            _integer(function.get("memory_bytes"), "function.memory"),
            _integers(function.get("allowed_node_indices"), "allowed nodes"),
            _strings(function.get("required_interfaces"), "interfaces"),
            _string(function.get("io_zone"), "function.io_zone"),
            _integers(function.get("period_ns"), "function.periods"),
            _execution(function.get("cpu_execution_ns")),
        ))
    return tuple(result)


def _edges(raw: dict[str, JsonValue]) -> tuple[Edge, ...]:
    result: list[Edge] = []
    for value in _array(raw.get("edges"), "edges"):
        edge = _mapping(value, "edge")
        rates = tuple(
            tuple(_integers(rate, "edge.rate"))
            for rate in _array(edge.get("rates"), "edge.rates")
        )
        if any(len(rate) != 2 for rate in rates):
            raise ModelParseError(detail="each edge rate needs numerator/denominator")
        result.append(Edge(
            _string(edge.get("id"), "edge.id"),
            _integer(edge.get("source_function_index"), "edge.source"),
            _integer(edge.get("destination_function_index"), "edge.destination"),
            _integer(edge.get("payload_bytes"), "edge.payload"),
            tuple((rate[0], rate[1]) for rate in rates),
        ))
    return tuple(result)


def _links(raw: dict[str, JsonValue]) -> tuple[Link, ...]:
    return tuple(
        Link(_string(link.get("id"), "link.id"),
             _integer(link.get("source_node_index"), "link.source"),
             _integer(link.get("destination_node_index"), "link.destination"),
             _integer(link.get("bandwidth_bytes_per_second"), "link.capacity"))
        for link in (
            _mapping(value, "link")
            for value in _array(raw.get("links"), "links")
        )
    )


def _relations(raw: dict[str, JsonValue]) -> tuple[Relation, ...]:
    result: list[Relation] = []
    for value in _array(raw.get("relations"), "relations"):
        relation = _mapping(value, "relation")
        try:
            kind = RelationKind(_string(relation.get("kind"), "relation.kind"))
        except ValueError as error:
            raise ModelParseError(detail="unknown relation kind") from error
        result.append(Relation(kind, _integers(
            relation.get("function_indices"), "relation.functions")))
    return tuple(result)


def _routes(raw: dict[str, JsonValue]) -> tuple[tuple[RouteCandidate, ...], ...]:
    result: list[tuple[RouteCandidate, ...]] = []
    for edge_index, value in enumerate(
            _array(raw.get("route_candidates"), "route_candidates")):
        route_set = _mapping(value, "route set")
        if _integer(route_set.get("edge_index"), "route edge") != edge_index:
            raise ModelParseError(detail="route sets must follow edge order")
        candidates = []
        for candidate_value in _array(route_set.get("candidates"), "candidates"):
            candidate = _mapping(candidate_value, "candidate")
            candidates.append(RouteCandidate(
                _integer(candidate.get("source_node_index"), "route source"),
                _integer(candidate.get("destination_node_index"), "route destination"),
                _integers(candidate.get("link_indices"), "route links"),
            ))
        result.append(tuple(candidates))
    return tuple(result)


def _objective(raw: dict[str, JsonValue]) -> Objective:
    value = _mapping(raw.get("objective"), "objective")
    try:
        kind = ObjectiveKind(_string(value.get("kind"), "objective.kind"))
    except ValueError as error:
        raise ModelParseError(detail="unknown objective kind") from error
    return Objective(kind, _integers(value.get("scenario_weights"), "weights"),
                     _integer(value.get("cpu_weight"), "cpu weight"),
                     _integer(value.get("traffic_weight"), "traffic weight"),
                     _integer(value.get("cpu_scale_ppm"), "cpu scale"),
                     _integer(value.get("traffic_scale_bytes_per_second"),
                              "traffic scale"))


def parse_model(text: str) -> MappingMilpModel:
    try:
        decoded: JsonValue = json.loads(text)
    except json.JSONDecodeError as error:
        raise ModelParseError(detail="provider output is not JSON") from error
    raw = _mapping(decoded, "model")
    if _string(raw.get("input_status"), "input_status") != "ready":
        raise ModelParseError(detail="provider did not emit a ready model")
    scenarios = _strings(raw.get("scenarios"), "scenarios")
    model = MappingMilpModel(
        scenarios, _nodes(raw), _functions(raw), _edges(raw), _links(raw),
        _relations(raw), _routes(raw), _objective(raw),
        _integer(raw.get("maximum_exact_integer"), "maximum exact integer"),
    )
    if len(model.route_candidates) != len(model.edges):
        raise ModelParseError(detail="one route set is required per edge")
    return model
