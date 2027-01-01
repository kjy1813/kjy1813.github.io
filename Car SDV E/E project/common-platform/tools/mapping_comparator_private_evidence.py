from __future__ import annotations

from dataclasses import dataclass
from hashlib import sha256
import json
import os
from pathlib import Path
import stat
from typing import Final

from mapping_comparator_process import Record
from mapping_comparator_public import digest
from mapping_comparator_receipt_io import (
    close_descriptors,
    open_parent,
    open_regular,
)
from mapping_comparator_receipt_model import ReceiptError, VerifiedReceipt
from mapping_milp_model import JsonValue


FIELD_ORIGINS: Final[Record] = {
    "invoked_argv": "worker_constructed_and_passed_to_subprocess",
    "observed_child_return_code": "worker_observed_completed_process_return_code",
    "child_reported_method_status": "child_reported_json",
    "supervisor_eligibility": "supervisor_final_record",
    "pre_publication_execution_classification":
        "outer_classification_before_receipt_publication",
    "supervisor_failure_reason": "outer_supervisor_boundary",
}
SUPERVISOR_FAILURE_REASONS: Final[frozenset[str]] = frozenset({
    "spawn_failed", "supervisor_invalid_json", "supervisor_invalid_schema",
})
EVIDENCE_FIELDS: Final[frozenset[str]] = frozenset({
    "schema_version", "record_type", "access", "requested_method",
    "supervisor_method", "child_reported_method_status",
    "observed_child_return_code", "invoked_argv", "supervisor_eligibility",
    "pre_publication_execution_classification", "artifact_sha256",
    "supervisor_return_code", "supervisor_stdout_sha256",
    "supervisor_failure_reason", "field_origins",
})


@dataclass(frozen=True, slots=True)
class PrivateEvidenceMayExist(Exception):
    attempted_sha256: str

    def __str__(self) -> str:
        return "private_evidence_may_exist"


@dataclass(frozen=True, slots=True)
class ExecutionEvidenceInput:
    supervisor: Record
    requested_method: str
    supervisor_return_code: int | None
    supervisor_stdout: str | None
    pre_publication_classification: str
    artifact_sha256: str | None
    supervisor_failure_reason: str | None = None


def _optional_string(value: JsonValue) -> str | None:
    if value is None or isinstance(value, str):
        return value
    raise ReceiptError("invalid_private_execution_evidence")


def _optional_integer(value: JsonValue) -> int | None:
    if value is None or type(value) is int:
        return value
    raise ReceiptError("invalid_private_execution_evidence")


def _argv(value: JsonValue) -> list[str] | None:
    if value is None:
        return None
    if not isinstance(value, list) or not all(
            isinstance(argument, str) for argument in value):
        raise ReceiptError("invalid_private_execution_evidence")
    return list(value)


def execution_evidence_record(inputs: ExecutionEvidenceInput) -> Record:
    supervisor = inputs.supervisor
    supervisor_method = supervisor.get("method")
    method_status = supervisor.get("method_status")
    child_return_code = supervisor.get("child_return_code")
    child_command = supervisor.get("child_command")
    eligibility = supervisor.get("eligibility")
    return {
        "schema_version": 1,
        "record_type": "mapping_comparator_private_execution_evidence",
        "access": "operator_private",
        "requested_method": inputs.requested_method,
        "supervisor_method": supervisor_method
        if isinstance(supervisor_method, str) else None,
        "child_reported_method_status": method_status
        if isinstance(method_status, str) else None,
        "observed_child_return_code": child_return_code
        if type(child_return_code) is int else None,
        "invoked_argv": list(child_command)
        if isinstance(child_command, list) and all(
            isinstance(argument, str) for argument in child_command) else None,
        "supervisor_eligibility": eligibility
        if isinstance(eligibility, str) else None,
        "pre_publication_execution_classification":
            inputs.pre_publication_classification,
        "artifact_sha256": inputs.artifact_sha256,
        "supervisor_return_code": inputs.supervisor_return_code,
        "supervisor_stdout_sha256": sha256(
            inputs.supervisor_stdout.encode("utf-8")).hexdigest()
        if inputs.supervisor_stdout is not None else None,
        "supervisor_failure_reason": inputs.supervisor_failure_reason,
        "field_origins": FIELD_ORIGINS,
    }


def parse_execution_evidence(content: bytes) -> Record:
    try:
        decoded: JsonValue = json.loads(content)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ReceiptError("invalid_private_execution_evidence_json") from error
    if not isinstance(decoded, dict) or set(decoded) != EVIDENCE_FIELDS:
        raise ReceiptError("invalid_private_execution_evidence_schema")
    canonical = (json.dumps(
        decoded, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
        + "\n").encode("ascii")
    if content != canonical:
        raise ReceiptError("noncanonical_private_execution_evidence")
    if decoded.get("schema_version") != 1 or decoded.get("record_type") != \
            "mapping_comparator_private_execution_evidence" or \
            decoded.get("access") != "operator_private" or \
            decoded.get("field_origins") != FIELD_ORIGINS or \
            not isinstance(decoded.get("requested_method"), str) or \
            not isinstance(decoded.get(
                "pre_publication_execution_classification"), str):
        raise ReceiptError("invalid_private_execution_evidence_contract")
    supervisor_method = _optional_string(decoded.get("supervisor_method"))
    supervisor_eligibility = _optional_string(
        decoded.get("supervisor_eligibility"))
    supervisor_return_code = _optional_integer(
        decoded.get("supervisor_return_code"))
    supervisor_stdout_sha256 = decoded.get("supervisor_stdout_sha256")
    failure_reason = _optional_string(decoded.get("supervisor_failure_reason"))
    if failure_reason is None:
        if supervisor_method is None or supervisor_eligibility is None or \
                supervisor_return_code is None or \
                digest(supervisor_stdout_sha256) is None:
            raise ReceiptError("invalid_private_execution_evidence_contract")
    elif failure_reason not in SUPERVISOR_FAILURE_REASONS or \
            supervisor_stdout_sha256 is not None and \
            digest(supervisor_stdout_sha256) is None:
        raise ReceiptError("invalid_private_execution_evidence_contract")
    _optional_string(decoded.get("child_reported_method_status"))
    _optional_integer(decoded.get("observed_child_return_code"))
    _argv(decoded.get("invoked_argv"))
    artifact_digest = decoded.get("artifact_sha256")
    if artifact_digest is not None and digest(artifact_digest) is None:
        raise ReceiptError("invalid_private_execution_evidence_artifact")
    return decoded


def _read(descriptor: int, maximum: int) -> bytes:
    content = bytearray()
    try:
        while block := os.read(descriptor, 1024 * 1024):
            content.extend(block)
            if len(content) > maximum:
                raise ReceiptError("private_execution_evidence_too_large")
    except OSError as error:
        raise ReceiptError("private_execution_evidence_read_failed") from error
    return bytes(content)


def verify_execution_evidence(path: Path, receipt: VerifiedReceipt) -> Record:
    expected = digest(receipt.private_execution_evidence_sha256)
    if expected is None:
        raise ReceiptError("private_execution_evidence_not_declared")
    parent = open_parent(path)
    descriptor = -1
    try:
        descriptor = open_regular(parent, path.name, immutable=True)
        content = _read(descriptor, 1024 * 1024)
    finally:
        close_failed = close_descriptors(descriptor, parent)
    if close_failed:
        raise ReceiptError("private_execution_evidence_descriptor_close_failed")
    if sha256(content).hexdigest() != expected:
        raise ReceiptError("private_execution_evidence_digest_mismatch")
    record = parse_execution_evidence(content)
    if record.get("artifact_sha256") != receipt.artifact_sha256:
        raise ReceiptError("private_execution_evidence_artifact_mismatch")
    if record.get("requested_method") != receipt.method or \
            record.get("supervisor_method") != receipt.method:
        raise ReceiptError("private_execution_evidence_method_mismatch")
    if record.get("pre_publication_execution_classification") != \
            receipt.classification:
        raise ReceiptError("private_execution_evidence_classification_mismatch")
    return record


def publish_execution_evidence(path: Path, record: Record) -> str:
    content = (json.dumps(
        record, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
        + "\n").encode("ascii")
    attempted_digest = sha256(content).hexdigest()
    parent = open_parent(path)
    temporary = -1
    linked = False
    try:
        try:
            temporary = os.open(
                ".", os.O_RDWR | os.O_TMPFILE | os.O_CLOEXEC, 0o600,
                dir_fd=parent)
        except OSError as error:
            raise ReceiptError("private_evidence_inode_unavailable") from error
        remaining = memoryview(content)
        while remaining:
            remaining = remaining[os.write(temporary, remaining):]
        os.fchmod(temporary, 0o400)
        os.fsync(temporary)
        owned = os.fstat(temporary)
        try:
            os.link(
                f"/proc/self/fd/{temporary}", path.name,
                dst_dir_fd=parent, follow_symlinks=True)
            linked = True
            published = os.stat(path.name, dir_fd=parent, follow_symlinks=False)
            if (published.st_dev, published.st_ino) != \
                    (owned.st_dev, owned.st_ino) or \
                    not stat.S_ISREG(published.st_mode):
                raise OSError("private_evidence_identity_changed")
            os.fsync(parent)
        except OSError as error:
            raise PrivateEvidenceMayExist(attempted_digest) from error
    except (ReceiptError, PrivateEvidenceMayExist):
        raise
    except OSError as error:
        if linked:
            raise PrivateEvidenceMayExist(attempted_digest) from error
        raise ReceiptError("private_evidence_publication_failed") from error
    finally:
        close_failed = close_descriptors(temporary, parent)
    if close_failed:
        if linked:
            raise PrivateEvidenceMayExist(attempted_digest)
        raise ReceiptError("private_evidence_descriptor_close_failed")
    return attempted_digest
