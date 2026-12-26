#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
import os
from pathlib import Path
import stat
import sys

from mapping_comparator_process import Record
from mapping_comparator_public import digest
from mapping_comparator_receipt_io import (
    close_descriptors,
    open_parent,
    open_regular,
)
from mapping_comparator_receipt_model import (
    PairingMayExist,
    ReceiptCapabilityUnavailable,
    ReceiptError,
    VerifiedReceipt,
    comparison_contract,
    parse_receipt,
    receipt_path,
    receipt_record,
    usable_observation,
    validate_receipt_contract,
)
from mapping_milp_model import JsonValue


def _read(descriptor: int, maximum: int) -> bytes:
    content = bytearray()
    try:
        while block := os.read(descriptor, 1024 * 1024):
            content.extend(block)
            if len(content) > maximum:
                raise ReceiptError("pair_entry_too_large")
    except OSError as error:
        raise ReceiptError("pair_entry_read_failed") from error
    return bytes(content)


def _hash(descriptor: int) -> str:
    value = sha256()
    try:
        while block := os.read(descriptor, 1024 * 1024):
            value.update(block)
    except OSError as error:
        raise ReceiptError("pair_entry_read_failed") from error
    return value.hexdigest()


def _verify_descriptors(
        artifact_descriptor: int, receipt_descriptor: int) -> VerifiedReceipt:
    try:
        artifact_status = os.fstat(artifact_descriptor)
        receipt_status = os.fstat(receipt_descriptor)
        os.lseek(artifact_descriptor, 0, os.SEEK_SET)
        os.lseek(receipt_descriptor, 0, os.SEEK_SET)
    except OSError as error:
        raise ReceiptError("pair_descriptor_state_unavailable") from error
    if artifact_status.st_nlink != 1 or receipt_status.st_nlink != 1 or \
            artifact_status.st_mode & 0o222 or receipt_status.st_mode & 0o222:
        raise ReceiptError("pair_entry_not_unique_immutable_regular_file")
    artifact_digest = _hash(artifact_descriptor)
    verified = parse_receipt(_read(receipt_descriptor, 1024 * 1024))
    if verified.artifact_sha256 != artifact_digest:
        raise ReceiptError("artifact_receipt_digest_mismatch")
    return verified


def verify_receipt(artifact: Path) -> VerifiedReceipt:
    parent = open_parent(artifact)
    artifact_descriptor = receipt_descriptor = -1
    try:
        artifact_descriptor = open_regular(parent, artifact.name, immutable=True)
        receipt_descriptor = open_regular(
            parent, receipt_path(artifact).name, immutable=True)
        verified = _verify_descriptors(
            artifact_descriptor, receipt_descriptor)
    finally:
        close_failed = close_descriptors(
            artifact_descriptor, receipt_descriptor, parent)
    if close_failed:
        raise ReceiptError("pair_descriptor_close_failed")
    return verified


def publish_receipt(artifact: Path, supervisor_artifact: Record,
                    classification: str, proof: str, identity: str,
                    elapsed_ns: int, target_ms: int, *, method: str,
                    comparison_contract: Record) -> VerifiedReceipt:
    receipt = validate_receipt_contract(VerifiedReceipt(
        "0" * 64, classification, proof, identity, elapsed_ns, target_ms,
        3, method, comparison_contract))
    parent = open_parent(artifact)
    artifact_descriptor = temporary = -1
    linked = False
    try:
        artifact_descriptor = open_regular(parent, artifact.name, immutable=True)
        artifact_digest = _hash(artifact_descriptor)
        expected = digest(supervisor_artifact.get("sha256"))
        final = digest(supervisor_artifact.get("file_sha256"))
        if expected != artifact_digest or final != artifact_digest:
            raise ReceiptError("supervisor_artifact_digest_mismatch")
        content = (json.dumps(
            receipt_record(artifact_digest, classification, proof, identity,
                           elapsed_ns, target_ms, method,
                           comparison_contract),
            sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        try:
            temporary = os.open(
                ".", os.O_RDWR | os.O_TMPFILE | os.O_CLOEXEC, 0o600,
                dir_fd=parent)
        except OSError as error:
            raise ReceiptCapabilityUnavailable(
                "anonymous_receipt_inode_unavailable") from error
        remaining = memoryview(content)
        while remaining:
            remaining = remaining[os.write(temporary, remaining):]
        os.fchmod(temporary, 0o400)
        os.fsync(temporary)
        owned = os.fstat(temporary)
        try:
            os.link(
                f"/proc/self/fd/{temporary}", receipt_path(artifact).name,
                dst_dir_fd=parent, follow_symlinks=True)
            linked = True
            published = os.stat(
                receipt_path(artifact).name, dir_fd=parent,
                follow_symlinks=False)
            if (published.st_dev, published.st_ino) != \
                    (owned.st_dev, owned.st_ino) or \
                    not stat.S_ISREG(published.st_mode):
                raise OSError("receipt_identity_changed")
            os.fsync(parent)
        except OSError as error:
            raise PairingMayExist("pairing_may_exist") from error
    except ReceiptError:
        raise
    except OSError as error:
        raise (PairingMayExist("pairing_may_exist") if linked
               else ReceiptError("receipt_publication_failed")) from error
    finally:
        close_failed = close_descriptors(artifact_descriptor, temporary, parent)
    if close_failed:
        raise (PairingMayExist("pairing_may_exist") if linked
               else ReceiptError("pair_descriptor_close_failed"))
    return VerifiedReceipt(
        artifact_digest, receipt.classification,
        receipt.dependency_proof_status, receipt.method_identity,
        receipt.elapsed_ns, receipt.target_ms, receipt.schema_version,
        receipt.method, receipt.comparison_contract)


def read_declared_artifact(
        artifact: Path) -> tuple[VerifiedReceipt | None, bytes]:
    parent = open_parent(artifact)
    descriptor = receipt_descriptor = -1
    try:
        descriptor = open_regular(parent, artifact.name, immutable=False)
        raw = _read(descriptor, 64 * 1024 * 1024)
        try:
            decoded: JsonValue = json.loads(raw)
        except (UnicodeDecodeError, json.JSONDecodeError) as error:
            raise ReceiptError("invalid_artifact_json") from error
        if not isinstance(decoded, dict):
            raise ReceiptError("invalid_artifact_schema")
        marker = decoded.get("comparator_observation")
        receipt_exists = False
        try:
            os.stat(
                receipt_path(artifact).name, dir_fd=parent,
                follow_symlinks=False)
            receipt_exists = True
        except FileNotFoundError:
            receipt_exists = False
        except OSError as error:
            raise ReceiptError("receipt_state_unavailable") from error
        if marker is None:
            if receipt_exists:
                raise ReceiptError("unexpected_receipt_for_standalone_artifact")
            verified = None
        else:
            if marker != {
                    "standalone_timing_claim": False,
                    "timing_classification":
                    "requires_digest_bound_outer_result"}:
                raise ReceiptError("invalid_comparator_observation_marker")
            if not receipt_exists:
                raise ReceiptError("comparator_artifact_missing_receipt")
            receipt_descriptor = open_regular(
                parent, receipt_path(artifact).name, immutable=True)
            verified = _verify_descriptors(descriptor, receipt_descriptor)
            if sha256(raw).hexdigest() != verified.artifact_sha256:
                raise ReceiptError("parsed_artifact_digest_mismatch")
    finally:
        close_failed = close_descriptors(descriptor, receipt_descriptor, parent)
    if close_failed:
        raise ReceiptError("pair_descriptor_close_failed")
    return verified, raw


def verify_declared_receipt(artifact: Path) -> VerifiedReceipt | None:
    verified, _ = read_declared_artifact(artifact)
    return verified


def main() -> int:
    if len(sys.argv) == 3 and sys.argv[1] == "--artifact":
        expected_comparison = None
    elif len(sys.argv) == 5 and sys.argv[1] == "--artifact" and \
            sys.argv[3] == "--expected-comparison-sha256":
        expected_comparison = digest(sys.argv[4])
        if expected_comparison is None:
            print(json.dumps({"status": "invalid", "reason": "invalid_arguments"}))
            return 2
    else:
        print(json.dumps({"status": "invalid", "reason": "invalid_arguments"}))
        return 2
    try:
        verified = verify_declared_receipt(Path(sys.argv[2]))
    except ReceiptError as error:
        print(json.dumps({"status": "invalid", "reason": error.reason},
                         separators=(",", ":")))
        return 1
    if verified is None:
        print(json.dumps({
            "status": "invalid", "reason": "comparator_marker_missing",
        }, separators=(",", ":")))
        return 1
    contract = verified.comparison_contract
    observed_comparison = digest(contract.get("comparison_sha256")) \
        if isinstance(contract, dict) else None
    if expected_comparison is not None and \
            observed_comparison != expected_comparison:
        print(json.dumps({
            "status": "invalid", "reason": "comparison_digest_mismatch",
            "authenticity_proven": False,
            "same_uid_replacement_prevented": False,
        }, separators=(",", ":")))
        return 1
    usable = usable_observation(verified)
    print(json.dumps({
        "status": "valid", "classification": verified.classification,
        "artifact_sha256": verified.artifact_sha256,
        "receipt_schema_version": verified.schema_version,
        "method": verified.method,
        "comparison_contract": verified.comparison_contract,
        "usable_observation": usable,
        "study_eligible": expected_comparison is not None and usable,
        "authenticity_proven": False,
        "same_uid_replacement_prevented": False,
    }, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
