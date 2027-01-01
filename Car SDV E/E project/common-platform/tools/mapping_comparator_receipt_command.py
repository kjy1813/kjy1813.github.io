from __future__ import annotations

import json
from pathlib import Path

from mapping_comparator_private_evidence import verify_execution_evidence
from mapping_comparator_public import digest
from mapping_comparator_receipt_model import ReceiptError, usable_observation


def _arguments(arguments: list[str]) -> tuple[Path, Path | None, str | None]:
    if len(arguments) % 2 != 0:
        raise ReceiptError("invalid_arguments")
    values: dict[str, str] = {}
    for index in range(0, len(arguments), 2):
        option = arguments[index]
        if option not in {
                "--artifact", "--private-execution-evidence",
                "--expected-comparison-sha256"} or option in values:
            raise ReceiptError("invalid_arguments")
        values[option] = arguments[index + 1]
    artifact = values.get("--artifact")
    expected_raw = values.get("--expected-comparison-sha256")
    expected = digest(expected_raw) if expected_raw is not None else None
    if artifact is None or expected_raw is not None and expected is None:
        raise ReceiptError("invalid_arguments")
    evidence = values.get("--private-execution-evidence")
    return Path(artifact), Path(evidence) if evidence is not None else None, expected


def _invalid(reason: str, code: int = 1) -> int:
    print(json.dumps(
        {"status": "invalid", "reason": reason}, separators=(",", ":")))
    return code


def run(arguments: list[str]) -> int:
    from mapping_comparator_receipt import verify_declared_receipt

    try:
        artifact, evidence_path, expected_comparison = _arguments(arguments)
        verified = verify_declared_receipt(artifact)
        if verified is None:
            raise ReceiptError("comparator_marker_missing")
        if verified.schema_version == 4:
            if evidence_path is None:
                raise ReceiptError("private_execution_evidence_required")
            verify_execution_evidence(evidence_path, verified)
            evidence_verified = True
        else:
            if evidence_path is not None:
                raise ReceiptError("unexpected_private_execution_evidence")
            evidence_verified = False
    except ReceiptError as error:
        return _invalid(error.reason, 2 if error.reason == "invalid_arguments" else 1)
    contract = verified.comparison_contract
    observed_comparison = digest(contract.get("comparison_sha256")) \
        if isinstance(contract, dict) else None
    if expected_comparison is not None and observed_comparison != expected_comparison:
        return _invalid("comparison_digest_mismatch")
    usable = usable_observation(
        verified, private_execution_evidence_verified=evidence_verified)
    print(json.dumps({
        "status": "valid", "classification": verified.classification,
        "artifact_sha256": verified.artifact_sha256,
        "receipt_schema_version": verified.schema_version,
        "method": verified.method,
        "comparison_contract": verified.comparison_contract,
        "private_execution_evidence_sha256":
            verified.private_execution_evidence_sha256,
        "private_execution_evidence_verified": evidence_verified,
        "usable_observation": usable,
        "study_eligible": expected_comparison is not None and usable and (
            verified.schema_version < 4 or evidence_verified),
        "authenticity_proven": False,
        "same_uid_replacement_prevented": False,
    }, separators=(",", ":")))
    return 0
