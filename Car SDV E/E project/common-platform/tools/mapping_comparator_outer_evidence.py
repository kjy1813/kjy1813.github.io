from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import subprocess

from mapping_comparator_private_evidence import (
    PrivateEvidenceMayExist,
    ExecutionEvidenceInput,
    execution_evidence_record,
    publish_execution_evidence,
)
from mapping_comparator_process import ComparatorProcessError, Record, hash_file
from mapping_comparator_public import digest
from mapping_comparator_receipt_model import ReceiptError


def paths_alias(left: Path, right: Path) -> bool:
    try:
        return left.resolve(strict=False) == right.resolve(strict=False)
    except RuntimeError as error:
        raise ComparatorProcessError(detail="path resolution failed") from error


@dataclass(frozen=True, slots=True)
class PrivateResultContext:
    evidence_path: Path | None
    requested_method: str
    supervisor: Record
    completed: subprocess.CompletedProcess[str] | None
    supervisor_failure_reason: str | None = None


def post_exit_observation(
        target: Path, supervisor_artifact: Record, status: str) -> Record:
    expected = digest(supervisor_artifact.get("sha256"))
    observed = hash_file(target).sha256
    return {
        "status": status,
        "sha256_after_exit": observed,
        "supervisor_sha256": expected,
        "hash_matches_supervisor": expected is not None and observed == expected,
        "same_inode_guaranteed": False,
        "toctou_limit": (
            "post-exit path hashing cannot prove the same inode against "
            "same-user path replacement"
        ),
    }


def publish_private_result(
        result: Record, context: PrivateResultContext
        ) -> tuple[int | None, str | None]:
    if context.evidence_path is None:
        return None, None
    classification = result.get("classification")
    artifact = result.get("artifact")
    artifact_digest = digest(artifact.get("sha256_after_exit")) \
        if isinstance(artifact, dict) else None
    if not isinstance(classification, str):
        raise ComparatorProcessError(detail="outer classification unavailable")
    try:
        record = execution_evidence_record(ExecutionEvidenceInput(
            supervisor=context.supervisor,
            requested_method=context.requested_method,
            supervisor_return_code=context.completed.returncode
            if context.completed is not None else None,
            supervisor_stdout=context.completed.stdout
            if context.completed is not None else None,
            pre_publication_classification=classification,
            artifact_sha256=artifact_digest,
            supervisor_failure_reason=context.supervisor_failure_reason,
        ))
        evidence_digest = publish_execution_evidence(
            context.evidence_path, record)
    except PrivateEvidenceMayExist as error:
        result["execution_classification"] = classification
        result["classification"] = "private_execution_evidence_may_exist"
        result["private_execution_evidence"] = {
            "status": "may_exist", "attempted_sha256": error.attempted_sha256}
        return 2, None
    except ReceiptError:
        result["execution_classification"] = classification
        result["classification"] = "private_execution_evidence_unavailable"
        result["private_execution_evidence"] = {"status": "not_created"}
        return 2, None
    result["private_execution_evidence"] = {
        "status": "committed", "sha256": evidence_digest}
    return None, evidence_digest


def terminal_with_private(
        code: int, result: Record,
        context: PrivateResultContext) -> tuple[int, Record]:
    evidence_code, _ = publish_private_result(result, context)
    return (evidence_code if evidence_code is not None else code), result
