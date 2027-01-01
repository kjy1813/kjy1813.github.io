from __future__ import annotations

# noqa: SIZE_OK - one canonical artifact boundary owns schema parsing and hashing.

from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
from string import hexdigits
from typing import TypeAlias, assert_never

from mapping_comparator_process import (
    ArtifactPublicationStatus,
    ComparatorProcessError,
    atomic_write,
)
from mapping_milp_model import JsonValue
from mapping_search_contract import SearchContract as FrozenSearchPolicy
from mapping_frozen_config import (
    CandidateConfig,
    FrozenConfigError,
    config_from_model,
    load_config,
    provider_arguments,
)


ProviderRecord: TypeAlias = dict[str, JsonValue]
SOURCE_VALIDATION_FIELDS = frozenset({
    "schema_version", "record_type", "candidate_status", "validation_status",
    "objective_numerator", "objective_denominator",
})


@dataclass(frozen=True, slots=True)
class ArtifactError(Exception):
    detail: str
    publication_status: ArtifactPublicationStatus | None = None

    def __str__(self) -> str:
        return self.detail

    def record(self) -> ProviderRecord:
        record: ProviderRecord = {"detail": self.detail}
        if self.publication_status is not None:
            record["artifact_publication_status"] = self.publication_status.value
        return record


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
    config: CandidateConfig
    assignment_node_indices: tuple[int, ...]
    route_candidate_indices: tuple[int, ...]
    source_validation: ProviderRecord
    hashes: IdentityHashes
    search_policy: FrozenSearchPolicy | None = None
    source_revision: str | None = None
    search_contract_integrity: str = "self_consistent_unverified"
    search_contract_sha256: str | None = None
    artifact_schema_version: int = 4

    def candidate_record(self) -> ProviderRecord:
        return {
            "assignment_node_indices": list(self.assignment_node_indices),
            "route_candidate_indices": list(self.route_candidate_indices),
        }

    def record(self) -> ProviderRecord:
        policy_record = None if self.search_policy is None else \
            self.search_policy.record()
        if self.artifact_schema_version < 4 and policy_record is not None:
            policy_record.pop("maximum_four_function_move_combinations")
        if self.artifact_schema_version == 1 and policy_record is not None:
            policy_record = {
                key: policy_record[key] for key in (
                    "incremental_objective_enabled",
                    "maximum_three_function_move_combinations",
                    "multi_start_allocation",
                )
            }
        record: ProviderRecord = {
            "schema_version": self.artifact_schema_version,
            "record_type": "frozen_mapping_candidate",
            "source_config": self.config.record(),
            "candidate": self.candidate_record(),
            "source_validation": self.source_validation,
            "hashes": self.hashes.record(),
            "search_policy_controls": policy_record,
        }
        if self.search_contract_integrity == "self_consistent_unverified":
            record["search_contract_integrity"] = {
                "sha256": self.search_contract_sha256,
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


def _search_policy(value: JsonValue, schema_version: int
                   ) -> FrozenSearchPolicy | None:
    if value is None:
        return None
    record = _mapping(value, "search_policy_controls")
    legacy = {"incremental_objective_enabled",
              "maximum_three_function_move_combinations",
              "multi_start_allocation"}
    current = {*legacy, "maximum_candidate_evaluations",
                "maximum_local_search_iterations", "maximum_wall_time_ms",
                "maximum_end_to_end_time_ms"}
    newest = {*current, "maximum_four_function_move_combinations"}
    expected = legacy if schema_version == 1 else \
        current if schema_version < 4 else newest
    if set(record) != expected:
        raise ArtifactError(detail="invalid search policy controls")
    allocation = _string(
        record.get("multi_start_allocation"), "multi_start_allocation")
    if allocation not in {"single", "greedy_share", "balanced",
                          "adaptive_balanced"}:
        raise ArtifactError(detail="unknown multi-start allocation")
    return FrozenSearchPolicy(
        _boolean(record.get("incremental_objective_enabled"),
                  "incremental_objective_enabled"),
        None if schema_version == 1 else _integer(
            record.get("maximum_candidate_evaluations"),
            "maximum_candidate_evaluations"),
        None if schema_version == 1 else _integer(
            record.get("maximum_local_search_iterations"),
            "maximum_local_search_iterations"),
        None if schema_version == 1 else _integer(
            record.get("maximum_wall_time_ms"), "maximum_wall_time_ms"),
        None if schema_version == 1 or
        record.get("maximum_end_to_end_time_ms") is None else _integer(
            record.get("maximum_end_to_end_time_ms"),
            "maximum_end_to_end_time_ms"),
        _integer(record.get("maximum_three_function_move_combinations"),
                   "maximum_three_function_move_combinations"),
        0 if schema_version < 4 else _integer(
            record.get("maximum_four_function_move_combinations"),
            "maximum_four_function_move_combinations"),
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


def validated_source_validation(record: ProviderRecord) -> ProviderRecord:
    if record.get("schema_version") != 1 or \
            record.get("record_type") != "candidate_validation" or \
            record.get("candidate_status") != "feasible" or \
            record.get("validation_status") != "feasible":
        raise ArtifactError(detail="invalid source validation contract")
    numerator = record.get("objective_numerator")
    denominator = record.get("objective_denominator")
    if type(numerator) is not int or numerator < 0 or \
            type(denominator) is not int or denominator <= 0:
        raise ArtifactError(detail="invalid source validation objective")
    return {
        "schema_version": 1,
        "record_type": "candidate_validation",
        "candidate_status": "feasible",
        "validation_status": "feasible",
        "objective_numerator": numerator,
        "objective_denominator": denominator,
    }


def source_validation_sha256(record: ProviderRecord) -> str:
    return canonical_sha256(validated_source_validation(record))


def source_validation_is_constrained(record: ProviderRecord) -> bool:
    return set(record) == SOURCE_VALIDATION_FIELDS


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
    source_validation = validated_source_validation(validation)
    identities = model_hashes(model)
    hashes = IdentityHashes(
        identities.model, identities.topology, identities.objective,
        identities.fixture_identity, canonical_sha256(config.record()),
        canonical_sha256(candidate), source_validation_sha256(validation),
    )
    source_revision = model.get("source_revision")
    if not isinstance(source_revision, str) or not source_revision:
        raise ArtifactError(detail="source revision is required for schema v2")
    contract_record = None if search_policy is None else search_policy.record()
    contract_sha256 = canonical_sha256(contract_record)
    return FrozenCandidate(
        config, assignments, routes, source_validation, hashes,
        search_policy, source_revision, "self_consistent_unverified",
        contract_sha256)


def write_artifact(path: Path, artifact: FrozenCandidate) -> None:
    content = (json.dumps(artifact.record(), sort_keys=True,
                          separators=(",", ":")) + "\n").encode("utf-8")
    try:
        atomic_write(path, content)
    except ComparatorProcessError as error:
        match error.publication_status:
            case ArtifactPublicationStatus.MAY_EXIST:
                raise ArtifactError(
                    detail="frozen candidate artifact may exist",
                    publication_status=ArtifactPublicationStatus.MAY_EXIST,
                ) from error
            case ArtifactPublicationStatus.NOT_PUBLISHED:
                raise ArtifactError(
                    detail="cannot write frozen candidate artifact",
                    publication_status=ArtifactPublicationStatus.NOT_PUBLISHED,
                ) from error
            case None:
                raise ArtifactError(
                    detail="cannot write frozen candidate artifact") from error
            case unreachable:
                assert_never(unreachable)


def load_artifact_bytes(content: bytes) -> FrozenCandidate:
    try:
        decoded: JsonValue = json.loads(content)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ArtifactError(detail="cannot read frozen candidate artifact") from error
    raw = _mapping(decoded, "artifact")
    schema_version = raw.get("schema_version")
    if schema_version not in {1, 2, 3, 4} or raw.get("record_type") != \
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
    search_policy = _search_policy(
        raw.get("search_policy_controls"), schema_version)
    integrity_status = "legacy_unverifiable"
    contract_sha256 = None
    if schema_version in {2, 3, 4}:
        integrity = _mapping(
            raw.get("search_contract_integrity"),
            "search_contract_integrity")
        if set(integrity) != {"sha256"}:
            raise ArtifactError(detail="invalid search contract integrity")
        contract_sha256 = _hash(
            integrity.get("sha256"), "search contract sha256")
        contract_record = None if search_policy is None else search_policy.record()
        if schema_version < 4 and contract_record is not None:
            contract_record.pop("maximum_four_function_move_combinations")
        if canonical_sha256(contract_record) != contract_sha256:
            raise ArtifactError(detail="search contract self-hash mismatch")
        integrity_status = "self_consistent_unverified"
        source_revision = raw.get("source_revision")
        if not isinstance(source_revision, str) or not source_revision:
            raise ArtifactError(detail="source revision is required for schema v2")
    source_validation_raw = _mapping(
        raw.get("source_validation"), "source_validation")
    source_validation = (
        validated_source_validation(source_validation_raw)
        if schema_version >= 3 else source_validation_raw
    )
    artifact = FrozenCandidate(
        config, assignments, routes,
        source_validation, hashes,
        search_policy,
        raw.get("source_revision") if isinstance(
            raw.get("source_revision"), str) else None,
        integrity_status, contract_sha256, schema_version)
    if canonical_sha256(config.record()) != hashes.source_config_sha256 or \
            canonical_sha256(artifact.candidate_record()) != \
            hashes.candidate_sha256 or (
                source_validation_sha256(artifact.source_validation)
                if schema_version >= 3 or source_validation_is_constrained(
                    artifact.source_validation) else provider_record_sha256(
                    artifact.source_validation)
            ) != hashes.source_validation_sha256:
        raise ArtifactError(detail="frozen candidate self-hash mismatch")
    return artifact


def load_artifact(path: Path) -> FrozenCandidate:
    try:
        content = path.read_bytes()
    except OSError as error:
        raise ArtifactError(detail="cannot read frozen candidate artifact") from error
    return load_artifact_bytes(content)
