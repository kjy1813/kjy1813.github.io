#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import errno
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import Callable, TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
RECEIPT_CLI = TOOLS / "mapping_comparator_receipt.py"
HOLDOUT = TOOLS / "mapping_holdout.py"
sys.path.insert(0, str(TOOLS))

JsonValue: TypeAlias = (
    str | int | float | bool | None
    | list["JsonValue"] | dict[str, "JsonValue"]
)

import mapping_comparator_outer_harness as outer  # noqa: E402
import mapping_comparator_receipt as receipt  # noqa: E402


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def write_artifact(path: Path, content: bytes = b'{}\n') -> str:
    path.write_bytes(content)
    path.chmod(0o400)
    return sha256(content).hexdigest()


def encoded_receipt(
        classification: str, proof: str, identity: str,
        elapsed_ns: int = 123, target_ms: int = 5_000) -> bytes:
    contract = receipt.comparison_contract(
        "greedy", "sized", "nominal", (), max(target_ms, 1))
    deadline = contract["deadline"]
    assert isinstance(deadline, dict)
    deadline["target_ms"] = target_ms
    record = receipt.receipt_record(
        "a" * 64, classification, proof, identity, elapsed_ns, target_ms,
        "greedy", contract)
    return (json.dumps(record, sort_keys=True, separators=(",", ":"))
            + "\n").encode("ascii")


def parse_rejected(content: bytes) -> bool:
    try:
        receipt.parse_receipt(content)
    except receipt.ReceiptError:
        return True
    return False


def operation_reason(
        operation: Callable[[], receipt.VerifiedReceipt]) -> str:
    try:
        operation()
    except receipt.ReceiptError as error:
        return error.reason
    except OSError:
        return "raw_oserror"
    return "accepted"


def publication_rejected(root: Path, name: str, classification: str,
                         proof: str, identity: str, elapsed_ns: int,
                         target_ms: int) -> bool:
    path = root / name
    artifact_digest = write_artifact(path)
    try:
        receipt.publish_receipt(
            path, {"sha256": artifact_digest, "file_sha256": artifact_digest},
            classification, proof, identity, elapsed_ns, target_ms,
            method="greedy",
            comparison_contract=receipt.comparison_contract(
                "greedy", "sized", "nominal", (), target_ms))
    except receipt.ReceiptError:
        return not receipt.receipt_path(path).exists()
    return False


def contradictory_supervisor_result(
        root: Path, provider: Path) -> tuple[int, dict[str, JsonValue]]:
    target = root / "contradictory-supervisor.json"
    original_run = outer.subprocess.run

    def fake_run(
            arguments: list[str], *, check: bool, capture_output: bool,
            text: bool) -> subprocess.CompletedProcess[str]:
        del check, capture_output, text
        artifact_path = Path(arguments[arguments.index("--artifact") + 1])
        content = b'contradictory-supervisor\n'
        artifact_path.write_bytes(content)
        artifact_path.chmod(0o400)
        artifact_digest = sha256(content).hexdigest()
        record = {
            "schema_version": 3,
            "record_type": "mapping_comparator_result",
            "eligibility": "approval_within_budget",
            "method": "greedy",
            "method_identity": "caller_override",
            "trusted_method_claim": True,
            "artifact": {
                "status": "written", "path": str(artifact_path),
                "sha256": artifact_digest, "file_sha256": artifact_digest,
            },
            "provenance": {"dependency_proof_status": "partial"},
        }
        return subprocess.CompletedProcess(
            arguments, 0, json.dumps(record, separators=(",", ":")), "")

    outer.subprocess.run = fake_run
    try:
        return outer.run([
            "--provider", str(provider), "--method", "greedy",
            "--budget-ms", "5000", "--artifact", str(target),
            "--fixture", "sized", "--objective", "nominal",
            "--fixture-arguments-json", json.dumps([
                "--functions", "4", "--partition", "train", "--seed", "101",
                "--scenario-weight", "1", "--cpu-weight", "10",
                "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
                "--traffic-scale-bytes-per-second", "1000000",
            ]),
        ])
    finally:
        outer.subprocess.run = original_run


def main() -> int:
    invalid_receipts = [
        encoded_receipt(
            "within_target_provenance_partial", "partial",
            "configured_builtin", -1),
        encoded_receipt(
            "within_target_provenance_partial", "partial",
            "configured_builtin", 0, 0),
        encoded_receipt(
            "within_target_provenance_partial", "partial",
            "configured_builtin", 5_000_000, 5),
        encoded_receipt(
            "within_target_posthoc_observed", "partial",
            "configured_builtin"),
        encoded_receipt(
            "within_target_provenance_partial", "complete",
            "configured_builtin"),
        encoded_receipt(
            "within_target_provenance_partial", "partial", "caller_override"),
        encoded_receipt(
            "within_target_untrusted_producer_override", "partial",
            "configured_builtin"),
    ]

    with TemporaryDirectory() as directory:
        root = Path(directory)
        publication_results = [
            publication_rejected(
                root, "publish-overbudget.json",
                "within_target_provenance_partial", "partial",
                "configured_builtin", 5_000_000, 5),
            publication_rejected(
                root, "publish-proof.json", "within_target_posthoc_observed",
                "partial", "configured_builtin", 123, 5_000),
            publication_rejected(
                root, "publish-identity.json",
                "within_target_provenance_partial", "partial",
                "caller_override", 123, 5_000),
        ]

        valid = root / "valid.json"
        valid_digest = write_artifact(valid)
        receipt.publish_receipt(
            valid, {"sha256": valid_digest, "file_sha256": valid_digest},
            "within_target_provenance_partial", "partial",
            "configured_builtin", 123, 5_000,
            method="greedy",
            comparison_contract=receipt.comparison_contract(
                "greedy", "sized", "nominal", (), 5_000))
        parent = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
        artifact_descriptor = os.open(valid.name, os.O_RDONLY, dir_fd=parent)
        receipt_descriptor = os.open(
            receipt.receipt_path(valid).name, os.O_RDONLY, dir_fd=parent)
        original_fstat = receipt.os.fstat
        original_lseek = receipt.os.lseek
        original_read = receipt.os.read
        original_stat = receipt.os.stat
        try:
            receipt.os.fstat = lambda descriptor: (_ for _ in ()).throw(
                OSError(errno.EIO, "private-fstat-path"))
            fstat_reason = operation_reason(lambda: receipt._verify_descriptors(
                artifact_descriptor, receipt_descriptor))
            receipt.os.fstat = original_fstat

            receipt.os.lseek = lambda descriptor, offset, whence: (
                _ for _ in ()).throw(OSError(errno.EIO, "private-lseek-path"))
            lseek_reason = operation_reason(lambda: receipt._verify_descriptors(
                artifact_descriptor, receipt_descriptor))
            receipt.os.lseek = original_lseek

            receipt.os.read = lambda descriptor, size: (_ for _ in ()).throw(
                OSError(errno.EIO, "private-read-path"))
            read_reason = operation_reason(lambda: receipt._verify_descriptors(
                artifact_descriptor, receipt_descriptor))
            receipt.os.read = original_read

            def fail_receipt_stat(
                    path: str | bytes | os.PathLike[str], *,
                    dir_fd: int | None = None,
                    follow_symlinks: bool = True) -> os.stat_result:
                if path == receipt.receipt_path(valid).name:
                    raise OSError(errno.EIO, "private-stat-path")
                return original_stat(
                    path, dir_fd=dir_fd, follow_symlinks=follow_symlinks)

            receipt.os.stat = fail_receipt_stat
            stat_reason = operation_reason(
                lambda: receipt.verify_declared_receipt(valid))
        finally:
            receipt.os.fstat = original_fstat
            receipt.os.lseek = original_lseek
            receipt.os.read = original_read
            receipt.os.stat = original_stat
            os.close(artifact_descriptor)
            os.close(receipt_descriptor)
            os.close(parent)

        fifo = root / "artifact.fifo"
        os.mkfifo(fifo, 0o400)
        try:
            receipt_cli = subprocess.run(
                [sys.executable, str(RECEIPT_CLI), "--artifact", str(fifo)],
                check=False, capture_output=True, text=True, timeout=1)
            receipt_cli_static = receipt_cli.returncode == 1 \
                and json.loads(receipt_cli.stdout).get("status") == "invalid" \
                and not receipt_cli.stderr
        except subprocess.TimeoutExpired:
            receipt_cli_static = False
        try:
            holdout = subprocess.run([
                sys.executable, str(HOLDOUT), "--provider", "/bin/false",
                "--artifact", str(fifo), "--holdout-seed", "303",
            ], check=False, capture_output=True, text=True, timeout=1)
            holdout_record = json.loads(holdout.stdout)
            holdout_static = holdout.returncode == 2 \
                and holdout_record.get("result_status") == "artifact_error" \
                and not holdout.stderr
        except subprocess.TimeoutExpired:
            holdout_static = False

        contradiction_code, contradiction = contradictory_supervisor_result(
            root, Path("/bin/false"))

        checks = [
            check(all(parse_rejected(content) for content in invalid_receipts),
                  "parser rejects invalid timing and contradictory field matrix"),
            check(all(publication_results),
                  "publisher rejects invalid timing and contradictory field matrix"),
            check(all(reason not in {"raw_oserror", "accepted"} for reason in (
                      fstat_reason, lseek_reason, read_reason, stat_reason)),
                  "receipt I/O failures normalize to static typed errors"),
            check(receipt_cli_static,
                  "receipt CLI rejects FIFO promptly without traceback"),
            check(holdout_static,
                  "holdout rejects FIFO promptly without traceback"),
            check(contradiction_code != 0
                  and contradiction.get("classification")
                  == "within_target_untrusted_producer_override",
                  "trusted claim with caller identity remains untrusted"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
