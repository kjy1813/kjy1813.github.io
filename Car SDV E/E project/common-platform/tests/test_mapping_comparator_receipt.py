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
from typing import Callable


TOOLS = Path(__file__).parents[1] / "tools"
HOLDOUT = TOOLS / "mapping_holdout.py"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_receipt as receipt  # noqa: E402


def artifact(path: Path, content: bytes = b'{"candidate":true}\n') -> str:
    path.write_bytes(content)
    path.chmod(0o400)
    return sha256(content).hexdigest()


def publish(path: Path, digest: str) -> receipt.VerifiedReceipt:
    return receipt.publish_receipt(
        path,
        {"sha256": digest, "file_sha256": digest},
        "within_target_provenance_partial",
        "partial",
        "configured_builtin",
        123,
        5_000,
        method="greedy",
        comparison_contract=receipt.comparison_contract(
            "greedy", "sized", "nominal", (), 5_000),
    )


def rejected(operation: Callable[[], receipt.VerifiedReceipt | None]) -> bool:
    try:
        operation()
    except receipt.ReceiptError:
        return True
    return False


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    with TemporaryDirectory() as directory:
        root = Path(directory)

        valid_path = root / "valid.json"
        valid_digest = artifact(valid_path)
        committed = publish(valid_path, valid_digest)
        verified = receipt.verify_receipt(valid_path)

        four_path = root / "four.json"
        four_digest = artifact(four_path)
        receipt.publish_receipt(
            four_path,
            {"sha256": four_digest, "file_sha256": four_digest},
            "within_target_provenance_partial", "partial",
            "configured_builtin", 123, 5_000, method="four",
            comparison_contract=receipt.comparison_contract(
                "four", "sized", "nominal", (), 5_000),
        )
        verified_four = receipt.verify_receipt(four_path)

        four_incremental_path = root / "four-incremental.json"
        four_incremental_digest = artifact(four_incremental_path)
        receipt.publish_receipt(
            four_incremental_path,
            {"sha256": four_incremental_digest,
             "file_sha256": four_incremental_digest},
            "within_target_provenance_partial", "partial",
            "configured_builtin", 123, 5_000, method="four_incremental",
            comparison_contract=receipt.comparison_contract(
                "four_incremental", "sized", "nominal", (), 5_000),
        )
        verified_four_incremental = receipt.verify_receipt(
            four_incremental_path)

        artifact_only = root / "artifact-only.json"
        artifact(artifact_only)

        receipt_only = root / "receipt-only.json"
        receipt.receipt_path(receipt_only).write_text("{}")

        mismatch = root / "mismatch.json"
        mismatch_digest = artifact(mismatch)
        publish(mismatch, mismatch_digest)
        mismatch.chmod(0o600)
        mismatch.write_bytes(b"changed\n")
        mismatch.chmod(0o400)

        ambiguous = root / "ambiguous.json"
        ambiguous_digest = artifact(ambiguous)
        publish(ambiguous, ambiguous_digest)
        os.link(ambiguous, root / "ambiguous-hard-link")

        collision = root / "collision.json"
        collision_digest = artifact(collision)
        collision_receipt = receipt.receipt_path(collision)
        collision_receipt.write_text("preserve")
        collision_receipt.chmod(0o400)

        capability = root / "capability.json"
        capability_digest = artifact(capability)
        original_open = receipt.os.open

        def reject_tmpfile(path: str | bytes | os.PathLike[str], flags: int,
                           mode: int = 0o777, *,
                           dir_fd: int | None = None) -> int:
            if flags & os.O_TMPFILE == os.O_TMPFILE:
                raise OSError(errno.EOPNOTSUPP, "injected")
            return original_open(path, flags, mode, dir_fd=dir_fd)

        receipt.os.open = reject_tmpfile
        try:
            capability_rejected = rejected(
                lambda: publish(capability, capability_digest))
        finally:
            receipt.os.open = original_open

        uncertain = root / "uncertain.json"
        uncertain_digest = artifact(uncertain)
        uncertain_receipt = receipt.receipt_path(uncertain)
        original_stat = receipt.os.stat

        def fail_receipt_postcheck(
                path: str | bytes | os.PathLike[str], *,
                dir_fd: int | None = None,
                follow_symlinks: bool = True) -> os.stat_result:
            if path == uncertain_receipt.name and dir_fd is not None:
                raise OSError(errno.EIO, "injected")
            return original_stat(
                path, dir_fd=dir_fd, follow_symlinks=follow_symlinks)

        receipt.os.stat = fail_receipt_postcheck
        try:
            uncertain_rejected = rejected(
                lambda: publish(uncertain, uncertain_digest))
        finally:
            receipt.os.stat = original_stat

        declared = root / "declared.json"
        declared_content = json.dumps({
            "comparator_observation": {
                "standalone_timing_claim": False,
                "timing_classification":
                "requires_digest_bound_outer_result",
            },
        }).encode("ascii")
        declared_digest = artifact(declared, declared_content)
        publish(declared, declared_digest)
        declared_verified, declared_raw = receipt.read_declared_artifact(declared)
        declared.chmod(0o600)
        declared.write_bytes(b'{"replacement":true}\n')
        declared.chmod(0o400)

        standalone_with_receipt = root / "standalone-with-receipt.json"
        standalone_digest = artifact(standalone_with_receipt)
        publish(standalone_with_receipt, standalone_digest)

        noncanonical = root / "noncanonical.json"
        noncanonical_digest = artifact(noncanonical)
        publish(noncanonical, noncanonical_digest)
        noncanonical_receipt = receipt.receipt_path(noncanonical)
        noncanonical_record = json.loads(noncanonical_receipt.read_text())
        noncanonical_receipt.chmod(0o600)
        noncanonical_receipt.write_text(json.dumps(noncanonical_record, indent=2))
        noncanonical_receipt.chmod(0o400)

        unavailable = root / "unavailable.json"
        unavailable_digest = artifact(unavailable)
        unavailable_receipt = receipt.publish_receipt(
            unavailable,
            {"sha256": unavailable_digest, "file_sha256": unavailable_digest},
            "within_target_provenance_unavailable",
            "unavailable",
            "configured_builtin",
            123,
            5_000,
            method="greedy",
            comparison_contract=receipt.comparison_contract(
                "greedy", "sized", "nominal", (), 5_000),
        )

        consumer_artifact = root / "consumer-artifact-only.json"
        artifact(consumer_artifact, declared_content)
        provider_started = root / "provider-started"
        provider = root / "provider.py"
        provider.write_text(
            "#!/usr/bin/env python3\n"
            "from pathlib import Path\n"
            f"Path({str(provider_started)!r}).write_text('started')\n"
        )
        provider.chmod(0o755)
        consumer = subprocess.run([
            sys.executable, str(HOLDOUT), "--provider", str(provider),
            "--artifact", str(consumer_artifact), "--holdout-seed", "303",
        ], check=False, capture_output=True, text=True)
        consumer_record = json.loads(consumer.stdout)

        checks = [
            check(verified_four.method == "four"
                  and verified_four.comparison_contract is not None,
                  "schema-v3 receipt parses the explicit four method"),
            check(verified_four_incremental.method == "four_incremental"
                  and verified_four_incremental.comparison_contract is not None,
                  "schema-v3 receipt attributes the four_incremental ablation"),
            check(committed == verified
                  and verified.classification
                  == "within_target_provenance_partial"
                  and receipt.receipt_path(valid_path).stat().st_mode & 0o077 == 0,
                  "valid immutable artifact and receipt verify as one pair"),
            check(rejected(lambda: receipt.verify_receipt(artifact_only)),
                  "artifact without receipt is never a committed pair"),
            check(rejected(lambda: receipt.verify_receipt(receipt_only)),
                  "receipt without artifact is never a committed pair"),
            check(rejected(lambda: receipt.verify_receipt(mismatch)),
                  "receipt digest mismatch fails closed"),
            check(rejected(lambda: receipt.verify_receipt(ambiguous)),
                  "multiply linked artifact is ambiguous and rejected"),
            check(rejected(lambda: publish(collision, collision_digest))
                  and collision_receipt.read_text() == "preserve",
                  "receipt collision preserves the existing entry"),
            check(capability_rejected
                  and not receipt.receipt_path(capability).exists(),
                  "O_TMPFILE unavailability creates no receipt"),
            check(uncertain_rejected and uncertain_receipt.exists(),
                  "post-link failure reports uncertainty and preserves receipt"),
            check(declared_verified is not None
                  and receipt.usable_observation(declared_verified)
                  and sha256(declared_raw).hexdigest() == declared_digest
                  and sha256(declared.read_bytes()).hexdigest()
                  != declared_digest,
                  "consumer retains the exact bytes verified by the receipt"),
            check(rejected(lambda: receipt.verify_declared_receipt(
                      standalone_with_receipt)),
                  "receipt beside a standalone artifact is ambiguous and rejected"),
            check(rejected(lambda: receipt.verify_receipt(noncanonical)),
                  "noncanonical receipt encoding is rejected"),
            check(not receipt.usable_observation(unavailable_receipt),
                  "unavailable dependency proof is never promoted to usable"),
            check(consumer.returncode == 2
                  and consumer_record["result_status"] == "artifact_error"
                  and consumer_record["holdout_candidate"] is None
                  and not provider_started.exists(),
                  "holdout consumer rejects artifact-only comparator output before provider"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
