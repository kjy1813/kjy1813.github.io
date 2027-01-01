#!/usr/bin/env python3

from __future__ import annotations

import json
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_launcher as launcher  # noqa: E402
import mapping_comparator_supervisor as supervisor  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


def arguments(target: Path) -> list[str]:
    return [
        "--provider", str(target.parent / "provider"),
        "--method", "greedy", "--budget-ms", "5000",
        "--artifact", str(target), "--fixture", "sized",
        "--objective", "nominal",
    ]


def completed(record: dict[str, JsonValue], code: int = 0
              ) -> subprocess.CompletedProcess[str]:
    return subprocess.CompletedProcess(
        args=[], returncode=code, stdout=json.dumps(record), stderr="")


def candidate_record(target: Path, record_type: str) -> dict[str, JsonValue]:
    staged = target.with_name(f".{target.name}.candidate.test")
    content = b"candidate\n"
    staged.write_bytes(content)
    staged.chmod(0o400)
    source = Path(launcher.__file__).resolve()
    return {
        "schema_version": 2,
        "record_type": record_type,
        "eligibility": "candidate_staged",
        "artifact": {
            "status": "staged", "staged_path": str(staged),
            "sha256": sha256(content).hexdigest(),
        },
        "provenance": {"files": [{
            "path": str(source),
            "sha256": sha256(source.read_bytes()).hexdigest(),
        }]},
        "timing": {},
    }


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    with TemporaryDirectory() as directory:
        root = Path(directory)
        original_worker = launcher._worker
        original_controller = supervisor._controller
        try:
            exit_target = root / "worker-exit.json"
            exit_worker_record = candidate_record(
                exit_target, "mapping_comparator_worker_result")
            launcher._worker = lambda _arguments: completed(
                exit_worker_record, 9)
            exit_code, exit_record = launcher.run(arguments(exit_target))

            schema_target = root / "worker-schema.json"
            schema_worker_record = candidate_record(
                schema_target, "forged_worker_result")
            launcher._worker = lambda _arguments: completed(
                schema_worker_record)
            schema_code, schema_record = launcher.run(arguments(schema_target))

            controller_target = root / "controller-schema.json"
            controller_record_source = candidate_record(
                controller_target, "forged_controller_result")
            controller_record_source["eligibility"] = "candidate_approved"
            supervisor._controller = lambda _arguments: completed({
                "schema_version": 2,
                "record_type": "forged_controller_result",
                "eligibility": "candidate_approved",
                "artifact": controller_record_source["artifact"],
                "provenance": controller_record_source["provenance"],
                "timing": {},
            })
            controller_code, controller_record = supervisor.run(
                arguments(controller_target))
        finally:
            launcher._worker = original_worker
            supervisor._controller = original_controller

        checks = [
            check(exit_code == 2
                  and exit_record["eligibility"] == "ineligible_runner_error",
                  "nonzero worker exit cannot approve a candidate claim"),
            check(schema_code == 2
                  and schema_record["eligibility"] == "ineligible_runner_error",
                  "worker schema is required before eligibility is interpreted"),
            check(controller_code == 2
                  and controller_record["eligibility"]
                  == "ineligible_runner_error",
                  "controller schema is required before approval is interpreted"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
