#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
RECEIPT_CLI = TOOLS / "mapping_comparator_receipt.py"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_receipt as receipt  # noqa: E402


JsonValue: TypeAlias = (
    str | int | float | bool | None
    | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def marker_content() -> bytes:
    return (json.dumps({
        "comparator_observation": {
            "standalone_timing_claim": False,
            "timing_classification": "requires_digest_bound_outer_result",
        },
    }, separators=(",", ":")) + "\n").encode("ascii")


def verify(path: Path, expected: str | None = None) -> tuple[int, Record]:
    arguments = [
        sys.executable, str(RECEIPT_CLI), "--artifact", str(path),
    ]
    if expected is not None:
        arguments.extend(("--expected-comparison-sha256", expected))
    completed = subprocess.run(
        arguments, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def write_pair(path: Path, contract: Record) -> Record:
    content = marker_content()
    path.write_bytes(content)
    path.chmod(0o400)
    artifact_digest = sha256(content).hexdigest()
    receipt.publish_receipt(
        path, {"sha256": artifact_digest, "file_sha256": artifact_digest},
        "within_target_provenance_partial", "partial", "configured_builtin",
        123, 5_000, method="greedy", comparison_contract=contract)
    persisted: JsonValue = json.loads(receipt.receipt_path(path).read_text())
    assert isinstance(persisted, dict)
    return persisted


def write_existing_receipt(path: Path, record: Record) -> None:
    path.write_bytes(marker_content())
    path.chmod(0o400)
    receipt_path = receipt.receipt_path(path)
    receipt_path.write_text(json.dumps(
        record, sort_keys=True, separators=(",", ":")) + "\n")
    receipt_path.chmod(0o400)


def main() -> int:
    fixture_arguments = ("--functions", "4", "--partition", "train")
    greedy = receipt.comparison_contract(
        "greedy", "sized", "nominal", fixture_arguments, 5_000)
    local = receipt.comparison_contract(
        "local", "sized", "nominal", fixture_arguments, 5_000)
    changed_input = receipt.comparison_contract(
        "greedy", "sized", "nominal",
        fixture_arguments + ("--seed", "102"), 5_000)
    changed_budget = receipt.comparison_contract(
        "greedy", "sized", "nominal", fixture_arguments, 5_001)
    comparison_digest = greedy.get("comparison_sha256")
    assert isinstance(comparison_digest, str)

    with TemporaryDirectory() as directory:
        root = Path(directory)
        current = root / "current.json"
        persisted = write_pair(current, greedy)
        unadmitted_code, unadmitted = verify(current)
        matched_code, matched = verify(current, comparison_digest)
        mismatched_code, mismatched = verify(current, "0" * 64)

        tampered = json.loads(json.dumps(persisted))
        tampered_contract = tampered.get("comparison_contract")
        assert isinstance(tampered_contract, dict)
        tampered_contract["method_attribution_sha256"] = "0" * 64
        tampered_path = root / "tampered.json"
        write_existing_receipt(tampered_path, tampered)
        tampered_code, tampered_result = verify(tampered_path)

        old_v3 = json.loads(json.dumps(persisted))
        current_contract = old_v3.get("comparison_contract")
        assert isinstance(current_contract, dict)
        old_v3["comparison_contract"] = {
            "sha256": "a" * 64,
            "fixture": current_contract["fixture"],
            "objective": current_contract["objective"],
            "deadline": current_contract["deadline"],
            "candidate_evaluation_budget_comparability":
                current_contract["candidate_evaluation_budget_comparability"],
        }
        old_v3_path = root / "old-v3.json"
        write_existing_receipt(old_v3_path, old_v3)
        old_v3_code, old_v3_result = verify(old_v3_path)
        old_v3_admission_code, old_v3_admission = verify(
            old_v3_path, "a" * 64)

        checks = [
            check(greedy.get("comparison_sha256")
                  == local.get("comparison_sha256")
                  and greedy.get("method_attribution_sha256")
                  != local.get("method_attribution_sha256"),
                  "equal held-constant inputs share a method-independent key"),
            check(greedy.get("comparison_sha256")
                  != changed_input.get("comparison_sha256")
                  and greedy.get("comparison_sha256")
                  != changed_budget.get("comparison_sha256"),
                  "changed held-constant input or budget changes comparison key"),
            check(matched_code == 0 and matched.get("study_eligible") is True
                  and matched.get("authenticity_proven") is False,
                  "matching preregistered digest admits without authenticity claim"),
            check(unadmitted_code == 0
                  and unadmitted.get("study_eligible") is False,
                  "verification without preregistration cannot admit a study"),
            check(mismatched_code != 0
                  and mismatched.get("reason") == "comparison_digest_mismatch",
                  "mismatched preregistered digest is rejected"),
            check(tampered_code != 0 and tampered_result.get("reason")
                  == "invalid_method_attribution_digest",
                  "method attribution digest is recomputed during verification"),
            check(old_v3_code == 0
                  and old_v3_result.get("study_eligible") is False
                  and old_v3_admission_code != 0
                  and old_v3_admission.get("reason")
                  == "comparison_digest_mismatch",
                  "old single-digest schema-v3 receipt cannot enter a study"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
