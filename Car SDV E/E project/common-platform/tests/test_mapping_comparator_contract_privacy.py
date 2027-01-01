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

import mapping_comparator_outer_harness as outer  # noqa: E402
from mapping_comparator_public import public_supervisor  # noqa: E402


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


def legacy_v2_receipt(artifact_digest: str, sensitive: str) -> bytes:
    record: Record = {
        "schema_version": 2,
        "record_type": "mapping_comparator_receipt",
        "commit_status": "committed",
        "artifact_sha256": artifact_digest,
        "classification": "within_target_provenance_partial",
        "dependency_proof_status": "partial",
        "method_identity": "configured_builtin",
        "method": "greedy",
        "comparison_contract": {
            "fixture": "sized",
            "objective": "nominal",
            "fixture_arguments": ["--private-path", sensitive],
            "deadline": {
                "target_ms": 5_000,
                "interpretation": "deadline_compliance_only",
                "child_budget_forwarding":
                    "full_requested_budget_without_setup_subtraction",
                "optimization_runtime_claimed": False,
            },
            "candidate_evaluation_budget_comparability": {
                "comparable_methods": [
                    "local", "multi", "balanced", "adaptive", "incremental",
                    "cycle",
                ],
                "excluded_methods": ["greedy", "scipy"],
            },
        },
        "trusted_production_claim": False,
        "external_e2e": {
            "clock": "perf_counter_ns",
            "scope":
                "outer_before_supervisor_spawn_through_stdout_capture_and_exit",
            "elapsed_ns": 123,
            "target_ms": 5_000,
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
    return (json.dumps(record, sort_keys=True, separators=(",", ":"))
            + "\n").encode("ascii")


def run_outer(root: Path, sensitive: str) -> tuple[int, Record, Path, Path]:
    target, evidence = root / "private-contract.json", root / "operator-private-execution.json"
    original_run = outer.subprocess.run

    def fake_run(
            arguments: list[str], *, check: bool, capture_output: bool,
            text: bool) -> subprocess.CompletedProcess[str]:
        del check, capture_output, text
        artifact = Path(arguments[arguments.index("--artifact") + 1])
        content = marker_content()
        artifact.write_bytes(content)
        artifact.chmod(0o400)
        digest = sha256(content).hexdigest()
        record: Record = {
            "schema_version": 3, "record_type": "mapping_comparator_result",
            "eligibility": "approval_within_budget", "method": "greedy",
            "method_identity": "configured_builtin", "trusted_method_claim": True,
            "method_status": "candidate_found", "child_return_code": 0,
            "child_command": ["/private/provider", "--secret", sensitive],
            "artifact": {"status": "written", "path": str(artifact),
                         "sha256": digest, "file_sha256": digest},
            "provenance": {"dependency_proof_status": "partial"}}
        return subprocess.CompletedProcess(
            arguments, 0, json.dumps(record, separators=(",", ":")), "")

    outer.subprocess.run = fake_run
    try:
        code, record = outer.run([
            "--provider", "/bin/false", "--method", "greedy",
            "--budget-ms", "5000", "--artifact", str(target),
            "--private-execution-evidence", str(evidence),
            "--fixture", "sized", "--objective", "nominal",
            "--fixture-arguments-json", json.dumps([
                "--functions", "4", "--private-path", sensitive,
            ]),
        ])
    finally:
        outer.subprocess.run = original_run
    return code, record, target, evidence


def run_rejected_outer(root: Path, sensitive: str) -> tuple[int, Record, Path]:
    target, evidence = root / "rejected-contract.json", root / "operator-private-rejection.json"
    original_run = outer.subprocess.run

    def fake_run(
            arguments: list[str], *, check: bool, capture_output: bool,
            text: bool) -> subprocess.CompletedProcess[str]:
        del check, capture_output, text
        record: Record = {
            "schema_version": 3, "record_type": "mapping_comparator_result",
            "eligibility": "ineligible_method_status", "method": "greedy",
            "method_status": "search_limit_reached", "child_return_code": 1,
            "child_command": ["/private/provider", "--license", sensitive],
            "artifact": {"status": "not_created"},
            "provenance": {"dependency_proof_status": "partial"}}
        return subprocess.CompletedProcess(
            arguments, 1, json.dumps(record, separators=(",", ":")), "")

    outer.subprocess.run = fake_run
    try:
        code, record = outer.run([
            "--provider", "/bin/false", "--method", "greedy",
            "--budget-ms", "5000", "--artifact", str(target),
            "--private-execution-evidence", str(evidence),
            "--fixture", "sized", "--objective", "nominal",
        ])
    finally:
        outer.subprocess.run = original_run
    return code, record, evidence


def verify(path: Path, evidence: Path | None = None) -> tuple[int, Record]:
    command = [sys.executable, str(RECEIPT_CLI), "--artifact", str(path)]
    if evidence is not None:
        command.extend(("--private-execution-evidence", str(evidence)))
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def main() -> int:
    sensitive = "/private/vehicle/token-DO-NOT-LEAK"
    with TemporaryDirectory() as directory:
        root = Path(directory)
        outer_code, public_record, target, evidence_path = run_outer(root, sensitive)
        rejected_code, rejected_public, rejected_evidence_path = run_rejected_outer(
            root, sensitive)
        receipt_file = target.with_name(f"{target.name}.receipt.json")
        persisted: JsonValue = json.loads(receipt_file.read_text())
        assert isinstance(persisted, dict)
        private_evidence: JsonValue = json.loads(evidence_path.read_text())
        assert isinstance(private_evidence, dict)
        rejected_evidence: JsonValue = json.loads(rejected_evidence_path.read_text())
        assert isinstance(rejected_evidence, dict)
        verify_code, verify_record = verify(target, evidence_path)

        legacy = root / "legacy-v2.json"
        content = marker_content()
        legacy.write_bytes(content)
        legacy.chmod(0o400)
        legacy_receipt = legacy.with_name(f"{legacy.name}.receipt.json")
        legacy_receipt.write_bytes(legacy_v2_receipt(sha256(content).hexdigest(), sensitive))
        legacy_receipt.chmod(0o400)
        legacy_code, legacy_record = verify(legacy)

        texts = (public_record, persisted, verify_record)
        public_text, persisted_text, verify_text = map(json.dumps, texts)
        contract = persisted.get("comparison_contract")
        assert isinstance(contract, dict)
        comparison_digest = contract.get("comparison_sha256")
        assert isinstance(comparison_digest, str)
        public_four = public_supervisor({
            "schema_version": 3, "record_type": "mapping_comparator_result",
            "eligibility": "approval_within_budget", "method": "four",
            "method_identity": "configured_builtin", "trusted_method_claim": True,
            "provenance": {"dependency_proof_status": "partial"},
        }, {"status": "written"})
        checks = [
            check(outer_code == 0 and sensitive not in public_text
                  and sensitive not in persisted_text
                  and sensitive not in verify_text,
                  "arbitrary CLI text never enters public result or receipt"),
            check("fixture_arguments" not in contract
                  and len(comparison_digest) == 64
                  and isinstance(
                      contract.get("method_attribution_sha256"), str)
                  and persisted.get("method") == "greedy"
                  and contract.get("deadline") == {
                      "target_ms": 5_000,
                      "interpretation": "deadline_compliance_only",
                      "child_budget_forwarding":
                          "full_requested_budget_without_setup_subtraction",
                      "optimization_runtime_claimed": False,
                  },
                  "digest contract retains private input and method attribution"),
            check(verify_code == 0
                  and verify_record.get("usable_observation") is True,
                  "new private-safe receipt remains usable"),
            check(private_evidence.get("child_reported_method_status")
                  == "candidate_found"
                  and private_evidence.get("observed_child_return_code") == 0
                  and private_evidence.get("invoked_argv")
                  == ["/private/provider", "--secret", sensitive]
                  and private_evidence.get("supervisor_eligibility")
                  == "approval_within_budget"
                  and private_evidence.get("pre_publication_execution_classification")
                  == "within_target_provenance_partial"
                  and evidence_path.stat().st_mode & 0o222 == 0,
                  "operator-private evidence retains exact actual execution"),
            check(persisted.get("private_execution_evidence_sha256")
                  == public_record.get("private_execution_evidence", {}).get(
                      "sha256")
                  == sha256(evidence_path.read_bytes()).hexdigest()
                  and sensitive not in public_text
                  and sensitive not in persisted_text,
                  "public receipt binds private evidence without disclosing it"),
            check(rejected_code == 1
                  and rejected_evidence.get("child_reported_method_status")
                  == "search_limit_reached"
                  and rejected_evidence.get("observed_child_return_code") == 1
                  and rejected_evidence.get("invoked_argv")
                  == ["/private/provider", "--license", sensitive]
                  and rejected_evidence.get("supervisor_eligibility")
                  == "ineligible_method_status"
                  and rejected_evidence.get("pre_publication_execution_classification")
                  == "supervisor_rejected"
                  and sensitive not in json.dumps(rejected_public),
                  "rejected execution retains exact private failure evidence"),
            check(legacy_code == 0 and sensitive not in json.dumps(legacy_record)
                  and legacy_record.get("usable_observation") is False
                  and legacy_record.get("comparison_contract") is None,
                  "legacy raw-contract receipt is compatible but safely unusable"),
            check(public_four.get("method") == "four",
                  "public privacy projection preserves the explicit four method"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
