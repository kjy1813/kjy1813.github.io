from __future__ import annotations

from dataclasses import dataclass
from typing import TypeAlias, assert_never

from mapping_milp_model import JsonValue


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class FrozenConfigError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class FrozenConfig:
    function_count: int
    partition: str
    seed: int
    objective: str
    scenario_weight: int
    cpu_weight: int
    traffic_weight: int
    cpu_scale_ppm: int
    traffic_scale_bytes_per_second: int

    def record(self) -> ProviderRecord:
        return {
            "function_count": self.function_count,
            "partition": self.partition,
            "seed": self.seed,
            "objective": self.objective,
            "scenario_weight": self.scenario_weight,
            "cpu_weight": self.cpu_weight,
            "traffic_weight": self.traffic_weight,
            "cpu_scale_ppm": self.cpu_scale_ppm,
            "traffic_scale_bytes_per_second":
                self.traffic_scale_bytes_per_second,
        }


@dataclass(frozen=True, slots=True)
class DiversifiedFrozenConfig:
    function_count: int
    node_count: int
    options_per_function: int
    scenario_count: int
    maximum_fan_out: int
    colocate_pair_count: int
    separate_node_pair_count: int
    separate_domain_pair_count: int
    node_cpu_capacity_microcores: int
    node_memory_capacity_bytes: int
    link_capacity_bytes_per_second: int
    partition: str
    seed: int
    objective: str
    scenario_weight: int
    cpu_weight: int
    traffic_weight: int
    cpu_scale_ppm: int
    traffic_scale_bytes_per_second: int

    def record(self) -> ProviderRecord:
        return {
            "fixture": "diversified",
            "function_count": self.function_count,
            "node_count": self.node_count,
            "options_per_function": self.options_per_function,
            "scenario_count": self.scenario_count,
            "maximum_fan_out": self.maximum_fan_out,
            "colocate_pair_count": self.colocate_pair_count,
            "separate_node_pair_count": self.separate_node_pair_count,
            "separate_domain_pair_count": self.separate_domain_pair_count,
            "node_cpu_capacity_microcores": self.node_cpu_capacity_microcores,
            "node_memory_capacity_bytes": self.node_memory_capacity_bytes,
            "link_capacity_bytes_per_second":
                self.link_capacity_bytes_per_second,
            "partition": self.partition,
            "seed": self.seed,
            "objective": self.objective,
            "scenario_weight": self.scenario_weight,
            "cpu_weight": self.cpu_weight,
            "traffic_weight": self.traffic_weight,
            "cpu_scale_ppm": self.cpu_scale_ppm,
            "traffic_scale_bytes_per_second":
                self.traffic_scale_bytes_per_second,
        }


CandidateConfig: TypeAlias = FrozenConfig | DiversifiedFrozenConfig


def _string(record: ProviderRecord, field: str) -> str:
    value = record.get(field)
    if not isinstance(value, str):
        raise FrozenConfigError(detail=f"{field} must be a string")
    return value


def _integer(record: ProviderRecord, field: str) -> int:
    value = record.get(field)
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise FrozenConfigError(
            detail=f"{field} must be a nonnegative integer")
    return value


def _objective(objective: ProviderRecord) -> tuple[str, int, int, int, int, int]:
    weights = objective.get("scenario_weights")
    if not isinstance(weights, list) or not weights:
        raise FrozenConfigError(detail="scenario weights must be a nonempty array")
    scenario_weight = weights[0]
    if isinstance(scenario_weight, bool) or not isinstance(scenario_weight, int) \
            or scenario_weight < 0 or any(weight != scenario_weight
                                          for weight in weights):
        raise FrozenConfigError(detail="fixture needs one uniform scenario weight")
    kinds = {"nominal_weighted_mean": "nominal", "robust_worst": "robust"}
    kind = _string(objective, "kind")
    if kind not in kinds:
        raise FrozenConfigError(detail="unknown objective kind")
    return (kinds[kind], scenario_weight,
            _integer(objective, "cpu_weight"),
            _integer(objective, "traffic_weight"),
            _integer(objective, "cpu_scale_ppm"),
            _integer(objective, "traffic_scale_bytes_per_second"))


def config_from_model(fixture: ProviderRecord,
                      objective: ProviderRecord) -> CandidateConfig:
    common = _objective(objective)
    name = fixture.get("name")
    if name == "sized-v1":
        return FrozenConfig(
            _integer(fixture, "function_count"), _string(fixture, "partition"),
            _integer(fixture, "seed"), *common)
    if name == "diversified-v1":
        return DiversifiedFrozenConfig(
            _integer(fixture, "function_count"),
            _integer(fixture, "node_count"),
            _integer(fixture, "options_per_function"),
            _integer(fixture, "scenario_count"),
            _integer(fixture, "maximum_fan_out"),
            _integer(fixture, "colocate_pair_count"),
            _integer(fixture, "separate_node_pair_count"),
            _integer(fixture, "separate_domain_pair_count"),
            _integer(fixture, "node_cpu_capacity_microcores"),
            _integer(fixture, "node_memory_capacity_bytes"),
            _integer(fixture, "link_capacity_bytes_per_second"),
            _string(fixture, "partition"), _integer(fixture, "seed"), *common)
    raise FrozenConfigError(detail="unsupported generated fixture")


def load_config(source: ProviderRecord) -> CandidateConfig:
    common = (
        _string(source, "objective"), _integer(source, "scenario_weight"),
        _integer(source, "cpu_weight"), _integer(source, "traffic_weight"),
        _integer(source, "cpu_scale_ppm"),
        _integer(source, "traffic_scale_bytes_per_second"),
    )
    if source.get("fixture") is None:
        return FrozenConfig(
            _integer(source, "function_count"), _string(source, "partition"),
            _integer(source, "seed"), *common)
    if source.get("fixture") == "diversified":
        return DiversifiedFrozenConfig(
            _integer(source, "function_count"), _integer(source, "node_count"),
            _integer(source, "options_per_function"),
            _integer(source, "scenario_count"),
            _integer(source, "maximum_fan_out"),
            _integer(source, "colocate_pair_count"),
            _integer(source, "separate_node_pair_count"),
            _integer(source, "separate_domain_pair_count"),
            _integer(source, "node_cpu_capacity_microcores"),
            _integer(source, "node_memory_capacity_bytes"),
            _integer(source, "link_capacity_bytes_per_second"),
            _string(source, "partition"), _integer(source, "seed"), *common)
    raise FrozenConfigError(detail="unknown source fixture")


def provider_arguments(config: CandidateConfig, partition: str,
                       seed: int) -> list[str]:
    common = [
        "--objective", config.objective, "--functions",
        str(config.function_count), "--partition", partition, "--seed", str(seed),
        "--scenario-weight", str(config.scenario_weight), "--cpu-weight",
        str(config.cpu_weight), "--traffic-weight", str(config.traffic_weight),
        "--cpu-scale-ppm", str(config.cpu_scale_ppm),
        "--traffic-scale-bytes-per-second",
        str(config.traffic_scale_bytes_per_second),
    ]
    match config:
        case FrozenConfig():
            return ["--fixture", "sized", *common]
        case DiversifiedFrozenConfig():
            return [
                "--fixture", "diversified", *common,
                "--ecus", str(config.node_count),
                "--options-per-function", str(config.options_per_function),
                "--scenario-count", str(config.scenario_count),
                "--max-fan-out", str(config.maximum_fan_out),
                "--colocate-pairs", str(config.colocate_pair_count),
                "--separate-node-pairs", str(config.separate_node_pair_count),
                "--separate-domain-pairs", str(config.separate_domain_pair_count),
                "--node-cpu-capacity-microcores",
                str(config.node_cpu_capacity_microcores),
                "--node-memory-capacity-bytes",
                str(config.node_memory_capacity_bytes),
                "--link-capacity-bytes-per-second",
                str(config.link_capacity_bytes_per_second),
            ]
        case unreachable:
            assert_never(unreachable)
