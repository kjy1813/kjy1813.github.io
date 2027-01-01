#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
OUTER = TOOLS / "mapping_comparator_outer_harness.py"
HOLDOUT = TOOLS / "mapping_holdout.py"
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


def run_json(command: list[str]) -> tuple[int, Record, str]:
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded, completed.stderr


def outer_command(
        provider: Path, artifact: Path, evidence: Path | None) -> list[str]:
    command = [sys.executable, str(OUTER)]
    if evidence is not None:
        command.extend(("--private-execution-evidence", str(evidence)))
    command.extend((
        "--provider", str(provider), "--method", "greedy",
        "--budget-ms", "5000", "--artifact", str(artifact),
        "--fixture", "sized", "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ))
    return command


def holdout_command(
        provider: Path, artifact: Path, evidence: Path | None) -> list[str]:
    command = [
        sys.executable, str(HOLDOUT), "--provider", str(provider),
        "--artifact", str(artifact), "--holdout-seed", "303",
    ]
    if evidence is not None:
        command.extend(("--private-execution-evidence", str(evidence)))
    return command


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_holdout_private_evidence.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1]).resolve()
    with TemporaryDirectory() as directory:
        root = Path(directory)
        artifact = root / "v4-artifact.json"
        evidence = root / "v4-private-evidence.json"
        outer_code, outer_record, outer_stderr = run_json(
            outer_command(provider, artifact, evidence))

        success_code, success, success_stderr = run_json(
            holdout_command(provider, artifact, evidence))
        missing_code, missing, missing_stderr = run_json(
            holdout_command(provider, artifact, None))

        tampered = root / "tampered-private-evidence.json"
        tampered_record: JsonValue = json.loads(evidence.read_text())
        assert isinstance(tampered_record, dict)
        tampered_record["requested_method"] = "local"
        tampered.write_text(json.dumps(
            tampered_record, sort_keys=True, separators=(",", ":")) + "\n")
        tampered.chmod(0o400)
        tampered_code, tampered_result, tampered_stderr = run_json(
            holdout_command(provider, artifact, tampered))

        legacy_artifact = root / "v3-artifact.json"
        legacy_code, legacy_record, legacy_stderr = run_json(
            outer_command(provider, legacy_artifact, None))
        unexpected_code, unexpected, unexpected_stderr = run_json(
            holdout_command(provider, legacy_artifact, evidence))

        public_output = json.dumps([
            outer_record, success, missing, tampered_result, legacy_record,
            unexpected,
        ])
        checks = [
            check(outer_code == 0 and legacy_code == 0
                  and not outer_stderr and not legacy_stderr,
                  "real outer CLI creates v4 and legacy comparator artifacts"),
            check(success_code == 0
                  and success.get("result_status") == "evaluated"
                  and success.get("evaluation_partition") == "holdout"
                  and success.get("holdout_seed") == 303
                  and not success_stderr,
                  "real v4 artifact and verified evidence complete holdout replay"),
            check(missing_code == 2
                  and missing.get("result_status") == "artifact_error"
                  and not missing_stderr,
                  "holdout rejects missing schema-v4 evidence"),
            check(tampered_code == 2
                  and tampered_result.get("result_status") == "artifact_error"
                  and not tampered_stderr,
                  "holdout rejects tampered schema-v4 evidence"),
            check(unexpected_code == 2
                  and unexpected.get("result_status") == "artifact_error"
                  and not unexpected_stderr,
                  "holdout rejects private evidence for a legacy receipt"),
            check(str(root) not in public_output,
                  "holdout results do not disclose private evidence paths"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
