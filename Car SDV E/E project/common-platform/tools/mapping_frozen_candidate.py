from __future__ import annotations

from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
from string import hexdigits
from typing import TypeAlias

from mapping_milp_model import JsonValue


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ArtifactError(Exception):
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
class IdentityHashes:
    source_model_sha256: str
    topology_sha256: str
    objective_config_sha256: str
    fixture_identity_sha256: str
    source_config_sha256: str
    candidate_sha256: str
    source_validation_sha256: str

    def record(self) -> ProviderRecord:
        return {
            "source_model_sha256": self.source_model_sha256,
            "topology_sha256": self.topology_sha256,
            "objective_config_sha256": self.objective_config_sha256,
            "fixture_identity_sha256": self.fixture_identity_sha256,
            "source_config_sha256": self.source_config_sha256,
            "candidate_sha256": self.candidate_sha256,
            "source_validation_sha256": self.source_validation_sha256,
        }


@dataclass(frozen=True, slots=True)
class ModelHashes:
    model: str
    topology: str
    objective: str
    fixture_identity: str


@dataclass(frozen=True, slots=True)
class FrozenCandidate:
    config: FrozenConfig
    assignment_node_indices: tuple[int, ...]
    route_candidate_indices: tuple[int, ...]
    source_validation: ProviderRecord
    hashes: IdentityHashes

    def candidate_record(self) -> ProviderRecord:
        return {
            "assignment_node_indices": list(self.assignment_node_indices),
            "route_candidate_indices": list(self.route_candidate_indices),
        }

    def record(self) -> ProviderRecord:
        return {
            "schema_version": 1,
            "record_type": "frozen_mapping_candidate",
            "source_config": self.config.record(),
            "candidate": self.candidate_record(),
            "source_validation": self.source_validation,
            "hashes": self.hashes.record(),
        }


def canonical_sha256(value: JsonValue) -> str:
    encoded = json.dumps(
        value, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
    ).encode("ascii")
    return sha256(encoded).hexdigest()


def _mapping(value: JsonValue, field: str) -> ProviderRecord:
    if not isinstance(value, dict):
        raise ArtifactError(detail=f"{field} must be an object")
    return value


def _array(value: JsonValue, field: str) -> list[JsonValue]:
    if not isinstance(value, list):
        raise ArtifactError(detail=f"{field} must be an array")
    return value


def _string(value: JsonValue, field: str) -> str:
    if not isinstance(value, str):
        raise ArtifactError(detail=f"{field} must be a string")
    return value


def _integer(value: JsonValue, field: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise ArtifactError(detail=f"{field} must be a nonnegative integer")
    return value


def _indices(value: JsonValue, field: str) -> tuple[int, ...]:
    return tuple(_integer(item, field) for item in _array(value, field))


def _hash(value: JsonValue, field: str) -> str:
    text = _string(value, field)
    if len(text) != 64 or any(character not in hexdigits for character in text):
        raise ArtifactError(detail=f"{field} must be a SHA-256 digest")
    return text.lower()


def _clean_record(record: ProviderRecord) -> ProviderRecord:
    return {key: value for key, value in record.items()
            if key != "provider_return_code"}


def provider_record_sha256(record: ProviderRecord) -> str:
    return canonical_sha256(_clean_record(record))


def _without(record: JsonValue, field: str) -> ProviderRecord:
    return {key: value for key, value in _mapping(record, field).items()
            if key not in {"cpu_execution_ns", "rates"}}


def model_hashes(record: ProviderRecord) -> ModelHashes:
    clean = _clean_record(record)
    fixture = _mapping(clean.get("fixture_config"), "fixture_config")
    fixture_identity = {
        key: value for key, value in fixture.items()
        if key not in {"partition", "seed"}
    }
    topology: ProviderRecord = {
        "scenarios": clean.get("scenarios"),
        "nodes": clean.get("nodes"),
        "functions": [_without(value, "function")
                      for value in _array(clean.get("functions"), "functions")],
        "edges": [_without(value, "edge")
                  for value in _array(clean.get("edges"), "edges")],
        "links": clean.get("links"),
        "relations": clean.get("relations"),
        "route_candidates": clean.get("route_candidates"),
    }
    objective = _mapping(clean.get("objective"), "objective")
    return ModelHashes(
        canonical_sha256(clean), canonical_sha256(topology),
        canonical_sha256(objective), canonical_sha256(fixture_identity),
    )


def _config(model: ProviderRecord) -> FrozenConfig:
    fixture = _mapping(model.get("fixture_config"), "fixture_config")
    objective = _mapping(model.get("objective"), "objective")
    weights = _indices(objective.get("scenario_weights"), "scenario weights")
    if not weights or any(weight != weights[0] for weight in weights):
        raise ArtifactError(detail="sized fixture needs one uniform scenario weight")
    kind = _string(objective.get("kind"), "objective.kind")
    objectives = {
        "nominal_weighted_mean": "nominal",
        "robust_worst": "robust",
    }
    if kind not in objectives:
        raise ArtifactError(detail="unknown objective kind")
    return FrozenConfig(
        _integer(fixture.get("function_count"), "function_count"),
        _string(fixture.get("partition"), "partition"),
        _integer(fixture.get("seed"), "seed"), objectives[kind], weights[0],
        _integer(objective.get("cpu_weight"), "cpu_weight"),
        _integer(objective.get("traffic_weight"), "traffic_weight"),
        _integer(objective.get("cpu_scale_ppm"), "cpu_scale_ppm"),
        _integer(objective.get("traffic_scale_bytes_per_second"),
                 "traffic_scale_bytes_per_second"),
    )


def create_artifact(model: ProviderRecord, validation: ProviderRecord,
                    assignments: tuple[int, ...], routes: tuple[int, ...]
                    ) -> FrozenCandidate:
    config = _config(model)
    candidate: ProviderRecord = {
        "assignment_node_indices": list(assignments),
        "route_candidate_indices": list(routes),
    }
    identities = model_hashes(model)
    hashes = IdentityHashes(
        identities.model, identities.topology, identities.objective,
        identities.fixture_identity, canonical_sha256(config.record()),
        canonical_sha256(candidate), provider_record_sha256(validation),
    )
    return FrozenCandidate(
        config, assignments, routes, _clean_record(validation), hashes)


def write_artifact(path: Path, artifact: FrozenCandidate) -> None:
    try:
        path.write_text(json.dumps(artifact.record(), sort_keys=True,
                                   separators=(",", ":")) + "\n")
    except OSError as error:
        raise ArtifactError(detail="cannot write frozen candidate artifact") from error


def load_artifact(path: Path) -> FrozenCandidate:
    try:
        decoded: JsonValue = json.loads(path.read_text())
    except (OSError, json.JSONDecodeError) as error:
        raise ArtifactError(detail="cannot read frozen candidate artifact") from error
    raw = _mapping(decoded, "artifact")
    if raw.get("schema_version") != 1 or raw.get("record_type") != \
            "frozen_mapping_candidate":
        raise ArtifactError(detail="unsupported frozen candidate schema")
    source = _mapping(raw.get("source_config"), "source_config")
    config = FrozenConfig(
        _integer(source.get("function_count"), "function_count"),
        _string(source.get("partition"), "partition"),
        _integer(source.get("seed"), "seed"),
        _string(source.get("objective"), "objective"),
        _integer(source.get("scenario_weight"), "scenario_weight"),
        _integer(source.get("cpu_weight"), "cpu_weight"),
        _integer(source.get("traffic_weight"), "traffic_weight"),
        _integer(source.get("cpu_scale_ppm"), "cpu_scale_ppm"),
        _integer(source.get("traffic_scale_bytes_per_second"), "traffic_scale"),
    )
    if config.partition not in {"train", "validation"}:
        raise ArtifactError(detail="source partition must be train or validation")
    if config.objective not in {"nominal", "robust"}:
        raise ArtifactError(detail="unknown source objective")
    candidate = _mapping(raw.get("candidate"), "candidate")
    assignments = _indices(candidate.get("assignment_node_indices"),
                           "assignment_node_indices")
    routes = _indices(candidate.get("route_candidate_indices"),
                      "route_candidate_indices")
    hashes_raw = _mapping(raw.get("hashes"), "hashes")
    hashes = IdentityHashes(*(
        _hash(hashes_raw.get(field), field) for field in (
            "source_model_sha256", "topology_sha256",
            "objective_config_sha256", "fixture_identity_sha256",
            "source_config_sha256", "candidate_sha256",
            "source_validation_sha256",
        )
    ))
    artifact = FrozenCandidate(
        config, assignments, routes,
        _mapping(raw.get("source_validation"), "source_validation"), hashes)
    if canonical_sha256(config.record()) != hashes.source_config_sha256 or \
            canonical_sha256(artifact.candidate_record()) != \
            hashes.candidate_sha256 or provider_record_sha256(
                artifact.source_validation) != hashes.source_validation_sha256:
        raise ArtifactError(detail="frozen candidate self-hash mismatch")
    return artifact


def provider_arguments(config: FrozenConfig, partition: str,
                       seed: int) -> list[str]:
    return [
        "--fixture", "sized", "--objective", config.objective,
        "--functions", str(config.function_count), "--partition", partition,
        "--seed", str(seed), "--scenario-weight", str(config.scenario_weight),
        "--cpu-weight", str(config.cpu_weight), "--traffic-weight",
        str(config.traffic_weight), "--cpu-scale-ppm",
        str(config.cpu_scale_ppm), "--traffic-scale-bytes-per-second",
        str(config.traffic_scale_bytes_per_second),
    ]
