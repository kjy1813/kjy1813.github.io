from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path

from mapping_comparator_contract import (
    ComparisonContractError,
    METHODS,
    build_comparison_contract,
    validate_legacy_comparison_contract,
    validated_comparison_contract,
)
from mapping_comparator_process import Record
from mapping_comparator_public import digest
from mapping_milp_model import JsonValue


RECEIPT_SUFFIX = ".receipt.json"
RECEIPT_MATRIX = {
    "within_target_posthoc_observed": {
        ("complete", "configured_builtin")},
    "within_target_provenance_partial": {
        ("partial", "configured_builtin")},
    "within_target_provenance_unavailable": {
        ("unavailable", "configured_builtin")},
    "within_target_untrusted_producer_override": {
        (proof, "caller_override")
        for proof in ("complete", "partial", "unavailable")},
    "within_target_untrusted_supervisor_override": {
        (proof, "caller_override")
        for proof in ("complete", "partial", "unavailable")},
}


@dataclass(frozen=True, slots=True)
class ReceiptError(Exception):
    reason: str

    def __str__(self) -> str:
        return self.reason


@dataclass(frozen=True, slots=True)
class ReceiptCapabilityUnavailable(ReceiptError):
    pass


@dataclass(frozen=True, slots=True)
class PairingMayExist(ReceiptError):
    pass


@dataclass(frozen=True, slots=True)
class VerifiedReceipt:
    artifact_sha256: str
    classification: str
    dependency_proof_status: str
    method_identity: str
    elapsed_ns: int
    target_ms: int
    schema_version: int = 1
    method: str | None = None
    comparison_contract: Record | None = None
    private_execution_evidence_sha256: str | None = None


def comparison_contract(
        method: str, fixture: str, objective: str,
        fixture_arguments: tuple[str, ...], target_ms: int) -> Record:
    try:
        return build_comparison_contract(
            method, fixture, objective, fixture_arguments, target_ms)
    except ComparisonContractError as error:
        raise ReceiptError(error.reason) from error


def _validated_comparison_contract(
        value: JsonValue, target_ms: int, method: str) -> Record:
    try:
        return validated_comparison_contract(value, target_ms, method)
    except ComparisonContractError as error:
        raise ReceiptError(error.reason) from error


def _validate_legacy_comparison_contract(
        value: JsonValue, target_ms: int) -> None:
    try:
        validate_legacy_comparison_contract(value, target_ms)
    except ComparisonContractError as error:
        raise ReceiptError(error.reason) from error


def validate_receipt_contract(receipt: VerifiedReceipt) -> VerifiedReceipt:
    if type(receipt.elapsed_ns) is not int or receipt.elapsed_ns < 0 or \
            type(receipt.target_ms) is not int or receipt.target_ms <= 0 or \
            receipt.elapsed_ns >= receipt.target_ms * 1_000_000:
        raise ReceiptError("invalid_receipt_timing")
    accepted = RECEIPT_MATRIX.get(receipt.classification, set())
    if (receipt.dependency_proof_status, receipt.method_identity) not in accepted:
        raise ReceiptError("invalid_receipt_classification_matrix")
    if receipt.schema_version in {1, 2, 3} and \
            receipt.private_execution_evidence_sha256 is not None:
        raise ReceiptError("invalid_legacy_receipt_execution_evidence")
    if receipt.schema_version == 1:
        if receipt.method is not None or receipt.comparison_contract is not None:
            raise ReceiptError("invalid_legacy_receipt_attribution")
        return receipt
    if receipt.schema_version == 2:
        if receipt.method not in METHODS or receipt.comparison_contract is not None:
            raise ReceiptError("invalid_legacy_receipt_attribution")
        return receipt
    if receipt.schema_version not in {3, 4} or receipt.method not in METHODS or \
            receipt.comparison_contract is None:
        raise ReceiptError("invalid_receipt_attribution")
    if receipt.schema_version == 4 and \
            digest(receipt.private_execution_evidence_sha256) is None:
        raise ReceiptError("invalid_receipt_execution_evidence")
    _validated_comparison_contract(
        receipt.comparison_contract, receipt.target_ms, receipt.method)
    return receipt


def receipt_path(artifact: Path) -> Path:
    return artifact.with_name(f"{artifact.name}{RECEIPT_SUFFIX}")


def parse_receipt(content: bytes) -> VerifiedReceipt:
    try:
        decoded: JsonValue = json.loads(content)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ReceiptError("invalid_receipt_json") from error
    if not isinstance(decoded, dict):
        raise ReceiptError("invalid_receipt_schema")
    schema_version = decoded.get("schema_version")
    common_fields = {
            "schema_version", "record_type", "commit_status",
            "artifact_sha256", "classification", "dependency_proof_status",
            "method_identity", "trusted_production_claim", "external_e2e",
            "limitations"}
    expected_fields = common_fields if schema_version == 1 else \
        common_fields | {"method", "comparison_contract"}
    if schema_version == 4:
        expected_fields |= {"private_execution_evidence_sha256"}
    if schema_version not in {1, 2, 3, 4} or set(decoded) != expected_fields:
        raise ReceiptError("invalid_receipt_schema")
    canonical = (json.dumps(
        decoded, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
        + "\n").encode("ascii")
    if content != canonical:
        raise ReceiptError("noncanonical_receipt_json")
    external = decoded.get("external_e2e")
    limitations = decoded.get("limitations")
    artifact_digest = digest(decoded.get("artifact_sha256"))
    classification = decoded.get("classification")
    proof = decoded.get("dependency_proof_status")
    identity = decoded.get("method_identity")
    if decoded.get("record_type") != "mapping_comparator_receipt" or \
            decoded.get("commit_status") != "committed" or \
            decoded.get("trusted_production_claim") is not False or \
            artifact_digest is None or not isinstance(classification, str) or \
            not isinstance(proof, str) or not isinstance(identity, str) or \
            not isinstance(external, dict) or set(external) != {
                "clock", "scope", "elapsed_ns", "target_ms",
                "complete_supervisor_subprocess", "excluded_scope"} or \
            external.get("clock") != "perf_counter_ns" or \
            external.get("scope") != \
            "outer_before_supervisor_spawn_through_stdout_capture_and_exit" or \
            type(external.get("elapsed_ns")) is not int or \
            type(external.get("target_ms")) is not int or \
            external.get("complete_supervisor_subprocess") is not True or \
            external.get("excluded_scope") != [
                "post_exit_artifact_hash", "post_exit_classification",
                "receipt_creation_and_publication", "outer_result_serialization",
                "stdout_flush", "outer_process_exit"] or \
            limitations != {
                "authenticity_proven": False,
                "same_uid_replacement_prevented": False,
            }:
        raise ReceiptError("invalid_receipt_contract")
    elapsed = external["elapsed_ns"]
    target = external["target_ms"]
    assert isinstance(elapsed, int) and isinstance(target, int)
    if schema_version == 2:
        _validate_legacy_comparison_contract(
            decoded.get("comparison_contract"), target)
    method = decoded.get("method")
    parsed_method = method if isinstance(method, str) else None
    return validate_receipt_contract(VerifiedReceipt(
        artifact_digest, classification, proof, identity, elapsed, target,
        schema_version, parsed_method,
        _validated_comparison_contract(
            decoded.get("comparison_contract"), target, parsed_method)
        if schema_version in {3, 4} and parsed_method in METHODS else None,
        digest(decoded.get("private_execution_evidence_sha256"))))


def receipt_record(artifact_digest: str, classification: str, proof: str,
                   identity: str, elapsed_ns: int, target_ms: int,
                   method: str, contract: Record,
                   private_execution_evidence_sha256: str | None = None) -> Record:
    record: Record = {
        "schema_version": 4
        if private_execution_evidence_sha256 is not None else 3,
        "record_type": "mapping_comparator_receipt",
        "commit_status": "committed",
        "artifact_sha256": artifact_digest,
        "classification": classification,
        "dependency_proof_status": proof,
        "method_identity": identity,
        "method": method,
        "comparison_contract": contract,
        "trusted_production_claim": False,
        "external_e2e": {
            "clock": "perf_counter_ns",
            "scope": "outer_before_supervisor_spawn_through_stdout_capture_and_exit",
            "elapsed_ns": elapsed_ns,
            "target_ms": target_ms,
            "complete_supervisor_subprocess": True,
            "excluded_scope": [
                "post_exit_artifact_hash", "post_exit_classification",
                "receipt_creation_and_publication", "outer_result_serialization",
                "stdout_flush", "outer_process_exit",
            ],
        },
        "limitations": {
            "authenticity_proven": False,
            "same_uid_replacement_prevented": False,
        },
    }
    if private_execution_evidence_sha256 is not None:
        record["private_execution_evidence_sha256"] = \
            private_execution_evidence_sha256
    return record


def usable_observation(
        receipt: VerifiedReceipt, *,
        private_execution_evidence_verified: bool = False) -> bool:
    try:
        validated = validate_receipt_contract(receipt)
    except ReceiptError:
        return False
    evidence_sufficient = validated.schema_version == 3 or \
        validated.schema_version == 4 and private_execution_evidence_verified
    return evidence_sufficient and validated.classification in {
        "within_target_posthoc_observed",
        "within_target_provenance_partial",
    }
