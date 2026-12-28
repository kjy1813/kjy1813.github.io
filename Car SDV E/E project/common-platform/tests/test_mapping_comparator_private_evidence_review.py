#!/usr/bin/env python3

from __future__ import annotations

from dataclasses import replace
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
RECEIPT_CLI = TOOLS / "mapping_comparator_receipt.py"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_outer_harness as outer  # noqa: E402
import mapping_comparator_private_evidence as private  # noqa: E402
from mapping_comparator_receipt import receipt_path, verify_receipt  # noqa: E402
from mapping_comparator_receipt_model import ReceiptError  # noqa: E402


JsonValue: TypeAlias = (
    str | int | float | bool | None
    | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]
FIXTURE_ARGUMENTS = [
    "--functions", "4", "--partition", "train", "--seed", "101",
    "--scenario-weight", "1", "--cpu-weight", "10", "--traffic-weight", "1",
    "--cpu-scale-ppm", "1000000",
    "--traffic-scale-bytes-per-second", "1000000",
]


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def outer_arguments(provider: Path, artifact: Path, evidence: Path) -> list[str]:
    return [
        "--private-execution-evidence", str(evidence),
        "--provider", str(provider), "--method", "greedy",
        "--budget-ms", "5000", "--artifact", str(artifact),
        "--fixture", "sized", "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def verify(artifact: Path, evidence: Path | None, expected: str) \
        -> tuple[int, Record]:
    command = [sys.executable, str(RECEIPT_CLI), "--artifact", str(artifact)]
    if evidence is not None:
        command.extend(("--private-execution-evidence", str(evidence)))
    command.extend(("--expected-comparison-sha256", expected))
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_private_evidence_review.py PROVIDER",
              file=sys.stderr)
        return 2
    provider = Path(sys.argv[1]).resolve()
    with TemporaryDirectory() as directory:
        root = Path(directory)

        artifact = root / "real-artifact.json"
        evidence = root / "real-private-evidence.json"
        real_code, real = outer.run(outer_arguments(provider, artifact, evidence))
        persisted: JsonValue = json.loads(receipt_path(artifact).read_text())
        private_record: JsonValue = json.loads(evidence.read_text())
        assert isinstance(persisted, dict) and isinstance(private_record, dict)
        contract = persisted.get("comparison_contract")
        assert isinstance(contract, dict)
        expected = contract.get("comparison_sha256")
        assert isinstance(expected, str)
        verified_code, verified = verify(artifact, evidence, expected)
        missing_code, missing = verify(artifact, None, expected)

        tampered_evidence = root / "tampered-private-evidence.json"
        tampered = dict(private_record)
        tampered["pre_publication_execution_classification"] = "posthoc_ineligible"
        tampered_evidence.write_text(json.dumps(
            tampered, sort_keys=True, separators=(",", ":")) + "\n")
        tampered_evidence.chmod(0o400)
        tampered_code, tampered_result = verify(artifact, tampered_evidence, expected)
        verified_receipt = verify_receipt(artifact)
        crosscheck_reasons: list[str] = []
        for field, value in (
                ("artifact_sha256", "0" * 64),
                ("supervisor_method", "local"),
                ("pre_publication_execution_classification", "posthoc_ineligible")):
            crosscheck = dict(private_record)
            crosscheck[field] = value
            crosscheck_content = (json.dumps(
                crosscheck, sort_keys=True, separators=(",", ":"))
                + "\n").encode("ascii")
            crosscheck_path = root / f"crosscheck-{field}.json"
            crosscheck_path.write_bytes(crosscheck_content)
            crosscheck_path.chmod(0o400)
            declared = replace(
                verified_receipt,
                private_execution_evidence_sha256=
                    sha256(crosscheck_content).hexdigest())
            try:
                private.verify_execution_evidence(crosscheck_path, declared)
            except ReceiptError as error:
                crosscheck_reasons.append(error.reason)
        missing_file_code, missing_file = verify(
            artifact, root / "absent-private-evidence.json", expected)

        hardlinked_evidence = root / "hardlinked-private-evidence.json"
        os.link(evidence, hardlinked_evidence)
        hardlink_code, hardlink_result = verify(
            artifact, hardlinked_evidence, expected)

        alias_target = root / "alias.json"
        calls = 0
        original_run = outer.subprocess.run

        def rejected_run(
                arguments: list[str], *, check: bool, capture_output: bool,
                text: bool) -> subprocess.CompletedProcess[str]:
            nonlocal calls
            del check, capture_output, text
            calls += 1
            record = {
                "schema_version": 3, "record_type": "mapping_comparator_result",
                "eligibility": "ineligible_method_status", "method": "greedy",
                "method_status": "search_limit_reached", "child_return_code": 1,
                "child_command": [str(provider), "--greedy"],
                "artifact": {"status": "not_created"},
                "provenance": {"dependency_proof_status": "partial"},
            }
            return subprocess.CompletedProcess(
                arguments, 1, json.dumps(record, separators=(",", ":")), "")

        outer.subprocess.run = rejected_run
        try:
            alias_code, alias = outer.run(
                outer_arguments(provider, alias_target, alias_target))
            collision_evidence = root / "preexisting-private-evidence.json"
            collision_evidence.write_text("operator-data")
            collision_code, collision = outer.run(outer_arguments(
                provider, root / "collision-artifact.json", collision_evidence))
            dangling_evidence = root / "dangling-private-evidence.json"
            dangling_evidence.symlink_to(root / "missing-private-target")
            dangling_code, dangling = outer.run(outer_arguments(
                provider, root / "dangling-artifact.json", dangling_evidence))
        finally:
            outer.subprocess.run = original_run

        mismatch_artifact = root / "method-mismatch.json"
        mismatch_evidence = root / "method-mismatch-private.json"

        def mismatch_run(
                arguments: list[str], *, check: bool, capture_output: bool,
                text: bool) -> subprocess.CompletedProcess[str]:
            del check, capture_output, text
            target = Path(arguments[arguments.index("--artifact") + 1])
            content = b'method-mismatch\n'
            target.write_bytes(content)
            target.chmod(0o400)
            digest = sha256(content).hexdigest()
            method = "greedy" if target.name == "uncertain.json" else "local"
            record = {
                "schema_version": 3, "record_type": "mapping_comparator_result",
                "eligibility": "approval_within_budget", "method": method,
                "method_status": "candidate_found", "child_return_code": 0,
                "child_command": [str(provider), f"--{method}"],
                "method_identity": "configured_builtin", "trusted_method_claim": True,
                "artifact": {"status": "written", "path": str(target),
                             "sha256": digest, "file_sha256": digest},
                "provenance": {"dependency_proof_status": "partial"},
            }
            return subprocess.CompletedProcess(
                arguments, 0, json.dumps(record, separators=(",", ":")), "")

        outer.subprocess.run = mismatch_run
        try:
            mismatch_code, mismatch = outer.run(outer_arguments(
                provider, mismatch_artifact, mismatch_evidence))
        finally:
            outer.subprocess.run = original_run

        uncertain_artifact = root / "uncertain.json"
        uncertain_evidence = root / "uncertain-private.json"
        original_fsync = private.os.fsync
        fsync_calls = 0

        def fail_parent_fsync(descriptor: int) -> None:
            nonlocal fsync_calls
            fsync_calls += 1
            if fsync_calls == 2:
                raise OSError("injected parent fsync failure")
            original_fsync(descriptor)

        outer.subprocess.run = mismatch_run
        private.os.fsync = fail_parent_fsync
        try:
            uncertain_code, uncertain = outer.run(outer_arguments(
                provider, uncertain_artifact, uncertain_evidence))
        finally:
            private.os.fsync = original_fsync
            outer.subprocess.run = original_run

        checks = [
            check(real_code == 0 and verified_code == 0
                  and verified.get("private_execution_evidence_verified") is True
                  and verified.get("study_eligible") is True,
                  "real outer execution produces verified schema-v4 evidence"),
            check(private_record.get("requested_method") == "greedy"
                  and private_record.get("supervisor_method") == "greedy"
                  and private_record.get("child_reported_method_status")
                  == "candidate_found"
                  and private_record.get("observed_child_return_code") == 0
                  and private_record.get(
                      "pre_publication_execution_classification")
                  == real.get("classification")
                  == persisted.get("classification")
                  and private_record.get("invoked_argv") == [
                      str(provider), "--fixture", "sized", "--objective",
                      "nominal", *FIXTURE_ARGUMENTS, "--greedy",
                      "--max-path-exploration-steps", "1000000",
                      "--max-end-to-end-time-ms", "5000"],
                  "private evidence labels sources and pre-publication outcome"),
            check(missing_code != 0 and missing.get("reason")
                  == "private_execution_evidence_required",
                  "schema-v4 admission rejects missing private evidence"),
            check(tampered_code != 0 and tampered_result.get("reason")
                  == "private_execution_evidence_digest_mismatch",
                  "schema-v4 admission rejects tampered private evidence"),
            check(crosscheck_reasons == [
                      "private_execution_evidence_artifact_mismatch",
                      "private_execution_evidence_method_mismatch",
                      "private_execution_evidence_classification_mismatch"],
                  "verified evidence binds artifact, method, and classification"),
            check(missing_file_code != 0 and missing_file.get("reason")
                  == "pair_entry_unavailable"
                  and hardlink_code != 0 and hardlink_result.get("reason")
                  == "pair_entry_not_unique_immutable_regular_file",
                  "missing and multiply linked private evidence fail closed"),
            check(alias_code != 0 and calls == 0
                  and alias.get("classification") == "refused_aliased_path",
                  "artifact and private evidence aliases fail before execution"),
            check(collision_code != 0 and dangling_code != 0 and calls == 0
                  and collision.get("classification")
                  == "refused_preexisting_path"
                  and dangling.get("classification")
                  == "refused_preexisting_path",
                  "private evidence collisions and dangling symlinks are refused"),
            check(mismatch_code != 0 and mismatch.get("classification")
                  == "supervisor_method_mismatch"
                  and not receipt_path(mismatch_artifact).exists(),
                  "supervisor method must match the requested method"),
            check(uncertain_code != 0
                  and uncertain.get("private_execution_evidence", {}).get(
                      "status") == "may_exist"
                  and isinstance(uncertain.get(
                      "private_execution_evidence", {}).get(
                          "attempted_sha256"), str)
                  and uncertain_evidence.exists(),
                  "post-link failure reports publication uncertainty"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
