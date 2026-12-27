#!/usr/bin/env python3

# --- How to run ---
# python3 tools/mapping_holdout.py --provider BUILD/mapping_solver_bridge \
#   --artifact frozen-candidate.json --holdout-seed 303
# ------------------

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import subprocess
import sys
from typing import TypeAlias

from mapping_frozen_candidate import (
    ArtifactError,
    FrozenCandidate,
    ModelHashes,
    model_hashes,
    provider_record_sha256,
    source_validation_sha256,
    source_validation_is_constrained,
)
from mapping_frozen_config import provider_arguments
from mapping_holdout_receipt import load_replay_artifact
from mapping_holdout_public import public_candidate
from mapping_milp_model import JsonValue, ModelParseError, parse_model


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ReplayOptions:
    provider: Path
    artifact: Path
    holdout_seed: int


@dataclass(frozen=True, slots=True)
class ReplayInputError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class ProviderError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


def usage() -> str:
    return (
        "mapping_holdout.py --provider PATH --artifact PATH "
        "--holdout-seed UINT64"
    )


def parse(argv: list[str]) -> ReplayOptions:
    values: dict[str, str] = {}
    index = 0
    while index < len(argv):
        option = argv[index]
        if option == "--help":
            print(usage())
            raise SystemExit(0)
        if option not in {"--provider", "--artifact", "--holdout-seed"}:
            raise ReplayInputError(detail=f"unknown option: {option}")
        if option in values:
            raise ReplayInputError(detail=f"duplicate option: {option}")
        if index + 1 >= len(argv):
            raise ReplayInputError(detail=f"{option} requires a value")
        values[option] = argv[index + 1]
        index += 2
    if set(values) != {"--provider", "--artifact", "--holdout-seed"}:
        raise ReplayInputError(detail="provider, artifact, and holdout seed are required")
    try:
        holdout_seed = int(values["--holdout-seed"])
    except ValueError as error:
        raise ReplayInputError(detail="holdout seed must be an integer") from error
    if not 0 <= holdout_seed <= 2**64 - 1:
        raise ReplayInputError(detail="holdout seed is outside uint64 range")
    return ReplayOptions(
        Path(values["--provider"]), Path(values["--artifact"]), holdout_seed)


def _provider_record(command: list[str], *, successful: bool) -> ProviderRecord:
    try:
        completed = subprocess.run(
            command, check=False, capture_output=True, text=True)
    except OSError as error:
        raise ProviderError(detail=str(error)) from error
    try:
        decoded: JsonValue = json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise ProviderError(detail="provider did not return one JSON record") from error
    if not isinstance(decoded, dict):
        raise ProviderError(detail="provider record must be an object")
    if successful and completed.returncode != 0:
        raise ProviderError(detail=f"provider exited {completed.returncode}")
    decoded["provider_return_code"] = completed.returncode
    return decoded


def _command(options: ReplayOptions, artifact: FrozenCandidate,
             partition: str, seed: int) -> list[str]:
    return [str(options.provider),
            *provider_arguments(artifact.config, partition, seed)]


def _validate_command(options: ReplayOptions, artifact: FrozenCandidate,
                      partition: str, seed: int) -> list[str]:
    command = [*_command(options, artifact, partition, seed),
               "--validate-candidate"]
    for node in artifact.assignment_node_indices:
        command.extend(("--assignment-node", str(node)))
    for route in artifact.route_candidate_indices:
        command.extend(("--route-candidate", str(route)))
    return command


def _source_checks(artifact: FrozenCandidate,
                   identities: ModelHashes) -> ProviderRecord:
    return {
        "source_model": identities.model == artifact.hashes.source_model_sha256,
        "source_topology": identities.topology == artifact.hashes.topology_sha256,
        "source_objective":
            identities.objective == artifact.hashes.objective_config_sha256,
        "source_fixture_identity": identities.fixture_identity ==
            artifact.hashes.fixture_identity_sha256,
        "candidate": True,
    }


def _is_feasible(record: ProviderRecord) -> bool:
    return (record.get("provider_return_code") == 0
            and record.get("candidate_status") == "feasible"
            and record.get("validation_status") == "feasible")


def _is_evaluated(record: ProviderRecord) -> bool:
    return (_is_feasible(record)
            or (record.get("provider_return_code") == 1
                and record.get("candidate_status") == "infeasible"
                and record.get("validation_status") == "infeasible_mapping"))


def _print(record: ProviderRecord) -> None:
    print(json.dumps(record, separators=(",", ":")))


def run(options: ReplayOptions) -> int:
    artifact = load_replay_artifact(options.artifact)
    if options.holdout_seed == artifact.config.seed:
        raise ReplayInputError(
            detail="holdout seed must differ from source seed")
    source_model = _provider_record([
        *_command(options, artifact, artifact.config.partition,
                  artifact.config.seed), "--emit-model",
    ], successful=True)
    parse_model(json.dumps(source_model, separators=(",", ":")))
    if artifact.search_contract_integrity != "legacy_unverifiable" and \
            source_model.get("source_revision") != artifact.source_revision:
        raise ArtifactError(detail="source provider revision mismatch")
    source_checks = _source_checks(artifact, model_hashes(source_model))
    if not all(source_checks.values()):
        raise ArtifactError(detail="source model identity mismatch")

    source_candidate = _provider_record(_validate_command(
        options, artifact, artifact.config.partition, artifact.config.seed),
        successful=False)
    if artifact.search_contract_integrity != "legacy_unverifiable" and \
            source_candidate.get("source_revision") != artifact.source_revision:
        raise ArtifactError(detail="source validation revision mismatch")
    source_feasible = _is_feasible(source_candidate)
    if source_feasible:
        validation_digest = (
            source_validation_sha256(source_candidate)
            if artifact.artifact_schema_version == 3 or
            source_validation_is_constrained(artifact.source_validation)
            else provider_record_sha256(source_candidate)
        )
        source_checks["source_validation"] = (
            validation_digest == artifact.hashes.source_validation_sha256)
    else:
        source_checks["source_validation"] = False
    if not source_feasible or not all(source_checks.values()):
        _print({
            "schema_version": 1,
            "record_type": "frozen_candidate_replay",
            "result_status": "not_run",
            "reason": "source_candidate_rejected",
            "checks": source_checks,
            "source_candidate": public_candidate(source_candidate),
            "holdout_candidate": None,
        })
        return 1

    holdout_model = _provider_record([
        *_command(options, artifact, "holdout", options.holdout_seed),
        "--emit-model",
    ], successful=True)
    parse_model(json.dumps(holdout_model, separators=(",", ":")))
    if artifact.search_contract_integrity != "legacy_unverifiable" and \
            holdout_model.get("source_revision") != artifact.source_revision:
        raise ArtifactError(detail="holdout provider revision mismatch")
    holdout_identities = model_hashes(holdout_model)
    checks = {
        **source_checks,
        "holdout_topology":
            holdout_identities.topology == artifact.hashes.topology_sha256,
        "holdout_objective": holdout_identities.objective ==
            artifact.hashes.objective_config_sha256,
        "holdout_fixture_identity": holdout_identities.fixture_identity ==
            artifact.hashes.fixture_identity_sha256,
    }
    if not all(checks.values()):
        _print({
            "schema_version": 1,
            "record_type": "frozen_candidate_replay",
            "result_status": "not_run",
            "reason": "holdout_model_identity_mismatch",
            "checks": checks,
            "source_candidate": public_candidate(source_candidate),
            "holdout_candidate": None,
        })
        return 1

    holdout_candidate = _provider_record(_validate_command(
        options, artifact, "holdout", options.holdout_seed), successful=False)
    if not _is_evaluated(holdout_candidate):
        raise ProviderError(detail="provider candidate validation failed")
    if artifact.search_contract_integrity != "legacy_unverifiable" and \
            holdout_candidate.get("source_revision") != artifact.source_revision:
        raise ArtifactError(detail="holdout validation revision mismatch")
    _print({
        "schema_version": 1,
        "record_type": "frozen_candidate_replay",
        "result_status": "evaluated",
        "evaluation_partition": "holdout",
        "holdout_seed": options.holdout_seed,
        "candidate": artifact.candidate_record(),
        "candidate_sha256": artifact.hashes.candidate_sha256,
        "artifact_hashes": artifact.hashes.record(),
        "source_search_policy_controls": None if artifact.search_policy is None
            else artifact.search_policy.record(),
        "source_search_contract_integrity":
            artifact.search_contract_integrity,
        "checks": checks,
        "source_candidate": public_candidate(source_candidate),
        "holdout_candidate": public_candidate(holdout_candidate),
        "holdout_feasible": _is_feasible(holdout_candidate),
    })
    return 0


def main() -> int:
    try:
        return run(parse(sys.argv[1:]))
    except ReplayInputError as error:
        print(f"mapping_holdout: {error}\n{usage()}", file=sys.stderr)
        return 2
    except ArtifactError:
        _print({
            "schema_version": 1,
            "record_type": "frozen_candidate_replay",
            "result_status": "artifact_error",
            "reason": "artifact_rejected",
            "source_candidate": None,
            "holdout_candidate": None,
        })
        return 2
    except (ProviderError, ModelParseError):
        _print({
            "schema_version": 1,
            "record_type": "frozen_candidate_replay",
            "result_status": "provider_error",
            "reason": "provider_or_model_rejected",
            "source_candidate": None,
            "holdout_candidate": None,
        })
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
