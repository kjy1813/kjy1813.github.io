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
HARNESS = TOOLS / "mapping_comparator_outer_harness.py"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_outer_harness as outer  # noqa: E402
import mapping_comparator_private_evidence as private  # noqa: E402
import mapping_comparator_receipt as receipt  # noqa: E402
from mapping_frozen_candidate import ArtifactError  # noqa: E402
from mapping_holdout_receipt import load_replay_artifact  # noqa: E402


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


def arguments(provider: Path, artifact: Path, evidence: Path) -> list[str]:
    return [
        "--private-execution-evidence", str(evidence),
        "--provider", str(provider), "--method", "greedy",
        "--budget-ms", "5000", "--artifact", str(artifact),
        "--fixture", "sized", "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def write_supervisor(root: Path, name: str, stdout: str) -> Path:
    path = root / name
    path.write_text(
        "#!/usr/bin/env python3\n"
        f"print({stdout!r}, flush=True)\n")
    path.chmod(0o755)
    return path


def cli_run(provider: Path, root: Path, name: str, stdout: str) -> tuple[
        int, Record, Record, str]:
    artifact = root / f"{name}.json"
    evidence = root / f"{name}.evidence.json"
    command = [sys.executable, str(HARNESS), "--supervisor-runner",
               str(write_supervisor(root, f"{name}.py", stdout)),
               *arguments(provider, artifact, evidence)]
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    evidence_record = private.parse_execution_evidence(evidence.read_bytes()) \
        if evidence.exists() else {}
    return completed.returncode, decoded, evidence_record, completed.stderr


def valid_supervisor(arguments_: list[str]) -> subprocess.CompletedProcess[str]:
    artifact = Path(arguments_[arguments_.index("--artifact") + 1])
    content = b"oracle-rereview\n"
    artifact.write_bytes(content)
    artifact.chmod(0o400)
    artifact_digest = sha256(content).hexdigest()
    record: Record = {
        "schema_version": 3,
        "record_type": "mapping_comparator_result",
        "eligibility": "approval_within_budget",
        "method": "greedy",
        "method_status": "candidate_found",
        "child_return_code": 0,
        "child_command": ["private-provider", "--greedy"],
        "method_identity": "configured_builtin",
        "trusted_method_claim": True,
        "artifact": {
            "status": "written", "path": str(artifact),
            "sha256": artifact_digest, "file_sha256": artifact_digest,
        },
        "provenance": {"dependency_proof_status": "partial"},
    }
    return subprocess.CompletedProcess(
        arguments_, 0, json.dumps(record, separators=(",", ":")), "")


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_oracle_rereview.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1]).resolve()
    with TemporaryDirectory() as directory:
        root = Path(directory)
        invalid_json = cli_run(provider, root, "invalid-json", "not-json")
        missing_method_record = {
            "schema_version": 3, "record_type": "mapping_comparator_result",
            "eligibility": "ineligible_runner_error",
            "artifact": {"status": "not_created"},
        }
        missing_method = cli_run(
            provider, root, "missing-method",
            json.dumps(missing_method_record, separators=(",", ":")))
        boolean_child_record = {
            **missing_method_record,
            "method": "greedy", "child_return_code": True,
        }
        boolean_child = cli_run(
            provider, root, "boolean-child",
            json.dumps(boolean_child_record, separators=(",", ":")))

        spawn_artifact = root / "spawn.json"
        spawn_evidence = root / "spawn.evidence.json"
        original_run = outer.subprocess.run
        outer.subprocess.run = lambda *unused, **unused_keywords: (_ for _ in ()).throw(
            OSError("private-spawn-path"))
        try:
            spawn_code, spawn = outer.run(arguments(
                provider, spawn_artifact, spawn_evidence))
        except OSError:
            spawn_code, spawn = 2, {}
        finally:
            outer.subprocess.run = original_run
        spawn_private = private.parse_execution_evidence(spawn_evidence.read_bytes()) \
            if spawn_evidence.exists() else {}

        original_publish = outer.publish_receipt
        outer.subprocess.run = lambda arguments_, **unused: valid_supervisor(arguments_)
        try:
            publication_failures: list[tuple[int, Record, Record, str]] = []
            for name, error, expected_classification in (
                    ("unavailable", receipt.ReceiptError("injected"),
                     "artifact_pairing_unavailable"),
                    ("capability", receipt.ReceiptCapabilityUnavailable("injected"),
                     "receipt_capability_unavailable"),
                    ("uncertain", receipt.PairingMayExist("injected"),
                     "pairing_may_exist")):
                publication_artifact = root / f"publication-{name}.json"
                publication_evidence = root / f"publication-{name}.evidence.json"
                outer.publish_receipt = (
                    lambda *unused, injected=error, **unused_keywords:
                    (_ for _ in ()).throw(injected))
                publication_code, publication = outer.run(arguments(
                    provider, publication_artifact, publication_evidence))
                publication_private = private.parse_execution_evidence(
                    publication_evidence.read_bytes())
                publication_failures.append((
                    publication_code, publication, publication_private,
                    expected_classification))
        finally:
            outer.publish_receipt = original_publish
            outer.subprocess.run = original_run

        loop = root / "loop"
        loop.symlink_to(loop)
        loop_command = [sys.executable, str(HARNESS),
                        *arguments(provider, root / "loop-artifact.json",
                                   loop / "evidence.json")]
        looped = subprocess.run(
            loop_command, check=False, capture_output=True, text=True)
        loop_result: JsonValue = json.loads(looped.stdout)
        assert isinstance(loop_result, dict)

        holdout_artifact = root / "holdout-v4.json"
        holdout_content = (json.dumps({
            "comparator_observation": {
                "standalone_timing_claim": False,
                "timing_classification": "requires_digest_bound_outer_result",
            },
        }, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        holdout_digest = sha256(holdout_content).hexdigest()
        holdout_artifact.write_bytes(holdout_content)
        holdout_artifact.chmod(0o400)
        receipt.publish_receipt(
            holdout_artifact,
            {"sha256": holdout_digest, "file_sha256": holdout_digest},
            "within_target_provenance_partial", "partial", "configured_builtin",
            123, 5_000, method="greedy",
            comparison_contract=receipt.comparison_contract(
                "greedy", "sized", "nominal", (), 5_000),
            private_execution_evidence_sha256="a" * 64)
        verified = receipt.verify_receipt(holdout_artifact)
        try:
            load_replay_artifact(holdout_artifact)
        except ArtifactError as error:
            holdout_reason = error.detail
        else:
            holdout_reason = "accepted"

        protocol_records = (invalid_json, missing_method, boolean_child)
        checks = [
            check(all(code != 0 and result.get("classification") == "harness_error"
                      and not stderr and evidence_record.get(
                          "supervisor_failure_reason") == expected
                      for (code, result, evidence_record, stderr), expected in zip(
                          protocol_records,
                          ("supervisor_invalid_json", "supervisor_invalid_schema",
                           "supervisor_invalid_schema"), strict=True)),
                  "invalid supervisor protocol writes parseable failure evidence"),
            check(spawn_code != 0 and spawn.get("classification") == "harness_error"
                  and spawn_private.get("supervisor_failure_reason") == "spawn_failed",
                  "supervisor spawn failure writes parseable failure evidence"),
            check(all(code != 0
                      and result.get("classification") == expected
                      and result.get("execution_classification")
                      == "within_target_provenance_partial"
                      and evidence_record.get(
                          "pre_publication_execution_classification")
                      == "within_target_provenance_partial"
                      and "outer_classification" not in evidence_record
                      for code, result, evidence_record, expected
                      in publication_failures),
                  "all receipt failures preserve pre-publication classification"),
            check(looped.returncode != 0
                  and loop_result.get("classification") == "harness_error"
                  and loop_result.get("private_execution_evidence", {}).get("status")
                  == "not_created"
                  and not looped.stderr and str(root) not in looped.stdout,
                  "symlink loops fail statically without path disclosure"),
            check(not receipt.usable_observation(verified),
                  "schema-v4 receipt alone is not a usable observation"),
            check(receipt.usable_observation(
                      verified, private_execution_evidence_verified=True),
                  "verified schema-v4 evidence enables receipt usability"),
            check(holdout_reason == "private execution evidence is required",
                  "holdout rejects schema-v4 receipt without evidence"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
