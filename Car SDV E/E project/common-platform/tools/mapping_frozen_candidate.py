from __future__ import annotations

from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
from string import hexdigits
from typing import TypeAlias

from mapping_milp_model import JsonValue
from mapping_frozen_config import (
    CandidateConfig,
    FrozenConfigError,
    config_from_model,
    load_config,
    provider_arguments,
)


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ArtifactError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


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
class FrozenSearchPolicy:
    incremental_objective_enabled: bool
    maximum_three_function_move_combinations: int
    multi_start_allocation: str

    def record(self) -> ProviderRecord:
        return {
            "incremental_objective_enabled": self.incremental_objective_enabled,
            "maximum_three_function_move_combinations":
                self.maximum_three_function_move_combinations,
            "multi_start_allocation": self.multi_start_allocation,
        }


@dataclass(frozen=True, slots=True)
class FrozenCandidate:
    config: CandidateConfig
    assignment_node_indices: tuple[int, ...]
    route_candidate_indices: tuple[int, ...]
    source_validation: ProviderRecord
    hashes: IdentityHashes
    search_policy: FrozenSearchPolicy | None = None
    source_revision: str | None = None

    def candidate_record(self) -> ProviderRecord:
        return {
            "assignment_node_indices": list(self.assignment_node_indices),
            "route_candidate_indices": list(self.route_candidate_indices),
        }

    def record(self) -> ProviderRecord:
        record: ProviderRecord = {
            "schema_version": 1,
            "record_type": "frozen_mapping_candidate",
            "source_config": self.config.record(),
            "candidate": self.candidate_record(),
            "source_validation": self.source_validation,
            "hashes": self.hashes.record(),
            "search_policy_controls": None if self.search_policy is None else
                self.search_policy.record(),
        }
        if self.source_revision is not None:
            record["source_revision"] = self.source_revision
        return record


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


def _boolean(value: JsonValue, field: str) -> bool:
    if not isinstance(value, bool):
        raise ArtifactError(detail=f"{field} must be a boolean")
    return value


def _search_policy(value: JsonValue) -> FrozenSearchPolicy | None:
    if value is None:
        return None
    record = _mapping(value, "search_policy_controls")
    expected = {
        "incremental_objective_enabled",
        "maximum_three_function_move_combinations",
        "multi_start_allocation",
    }
    if set(record) != expected:
        raise ArtifactError(detail="invalid search policy controls")
    allocation = _string(
        record.get("multi_start_allocation"), "multi_start_allocation")
    if allocation not in {"single", "greedy_share", "balanced"}:
        raise ArtifactError(detail="unknown multi-start allocation")
    return FrozenSearchPolicy(
        _boolean(record.get("incremental_objective_enabled"),
                 "incremental_objective_enabled"),
        _integer(record.get("maximum_three_function_move_combinations"),
                 "maximum_three_function_move_combinations"),
        allocation,
    )


def _indices(value: JsonValue, field: str) -> tuple[int, ...]:
    return tuple(_integer(item, field) for item in _array(value, field))


def _hash(value: JsonValue, field: str) -> str:
    text = _string(value, field)
    if len(text) != 64 or any(character not in hexdigits for character in text):
        raise ArtifactError(detail=f"{field} must be a SHA-256 digest")
    return text.lower()


def _clean_record(record: ProviderRecord) -> ProviderRecord:
    return {key: value for key, value in record.items()
            if key not in {"provider_return_code", "source_revision",
                           "source_revision_capture",
                           "source_revision_scope"}}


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


def _config(model: ProviderRecord) -> CandidateConfig:
    fixture = _mapping(model.get("fixture_config"), "fixture_config")
    objective = _mapping(model.get("objective"), "objective")
    try:
        return config_from_model(fixture, objective)
    except FrozenConfigError as error:
        raise ArtifactError(detail=str(error)) from error


def create_artifact(model: ProviderRecord, validation: ProviderRecord,
                    assignments: tuple[int, ...], routes: tuple[int, ...],
                    search_policy: FrozenSearchPolicy | None = None,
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
    source_revision = model.get("source_revision")
    return FrozenCandidate(
        config, assignments, routes, _clean_record(validation), hashes,
        search_policy, source_revision if isinstance(source_revision, str)
        else None)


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
    try:
        config = load_config(source)
    except FrozenConfigError as error:
        raise ArtifactError(detail=str(error)) from error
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
        _mapping(raw.get("source_validation"), "source_validation"), hashes,
        _search_policy(raw.get("search_policy_controls")),
        raw.get("source_revision") if isinstance(
            raw.get("source_revision"), str) else None)
    if canonical_sha256(config.record()) != hashes.source_config_sha256 or \
            canonical_sha256(artifact.candidate_record()) != \
            hashes.candidate_sha256 or provider_record_sha256(
                artifact.source_validation) != hashes.source_validation_sha256:
        raise ArtifactError(detail="frozen candidate self-hash mismatch")
    return artifact
