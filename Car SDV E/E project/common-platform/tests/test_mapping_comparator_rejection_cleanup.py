#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import Callable, TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_supervisor as supervisor  # noqa: E402
import mapping_comparator_stage as stage_support  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


Record: TypeAlias = dict[str, JsonValue]
StageSetup: TypeAlias = Callable[[], Path]


def arguments(target: Path, budget_ms: int = 5_000) -> list[str]:
    return [
        "--provider", str(target.parent / "unused-provider"),
        "--method", "greedy",
        "--budget-ms", str(budget_ms),
        "--artifact", str(target),
        "--fixture", "sized",
        "--objective", "nominal",
    ]


def candidate(target: Path, suffix: str) -> Path:
    return target.with_name(f".{target.name}.candidate.test-{suffix}")


def invoke(target: Path, setup: StageSetup, *, budget_ms: int = 5_000,
           valid_provenance: bool = True) -> tuple[int, Record, Path]:
    staged_holder: list[Path] = []

    def controller(_arguments: list[str]) -> subprocess.CompletedProcess[str]:
        staged = setup()
        staged_holder.append(staged)
        digest = sha256(staged.read_bytes()).hexdigest()
        source_digest = sha256(Path(supervisor.__file__).read_bytes()).hexdigest()
        record: Record = {
            "schema_version": 2,
            "record_type": "mapping_comparator_result",
            "eligibility": "candidate_approved",
            "artifact": {
                "status": "approved_staging",
                "staged_path": str(staged),
                "sha256": digest,
            },
            "provenance": {
                "files": [{
                    "path": str(Path(supervisor.__file__).resolve()),
                    "sha256": source_digest,
                }] if valid_provenance else [],
            },
            "timing": {"elapsed_ns": 1},
        }
        return subprocess.CompletedProcess(
            args=[], returncode=0, stdout=json.dumps(record), stderr="")

    original_controller = supervisor._controller
    supervisor._controller = controller
    try:
        code, record = supervisor.run(arguments(target, budget_ms))
    finally:
        supervisor._controller = original_controller
    return code, record, staged_holder[0]


def cleanup(record: Record) -> Record:
    artifact = record.get("artifact")
    if not isinstance(artifact, dict):
        return {}
    value = artifact.get("cleanup")
    return value if isinstance(value, dict) else {}


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        budget_target = root / "budget.json"
        budget_bytes = b"budget candidate\n"
        budget_code, budget_record, budget_stage = invoke(
            budget_target,
            lambda: write_stage(candidate(budget_target, "budget"), budget_bytes),
            budget_ms=0,
        )

        provenance_target = root / "provenance.json"
        provenance_bytes = b"provenance candidate\n"
        provenance_code, provenance_record, provenance_stage = invoke(
            provenance_target,
            lambda: write_stage(
                candidate(provenance_target, "provenance"), provenance_bytes),
            valid_provenance=False,
        )

        user_data = root / "user-data.txt"
        user_data.write_text("preserve me")

        preexisting_target = root / "preexisting.json"
        preexisting_stage = write_stage(
            candidate(preexisting_target, "preexisting"), b"user stage\n")
        _, preexisting_record, _ = invoke(
            preexisting_target, lambda: preexisting_stage,
            valid_provenance=False)

        outside_target = root / "outside.json"
        _, outside_record, _ = invoke(
            outside_target, lambda: user_data, valid_provenance=False)

        symlink_target = root / "symlink.json"
        symlink_stage = candidate(symlink_target, "symlink")

        def create_symlink() -> Path:
            symlink_stage.symlink_to(user_data)
            return symlink_stage

        _, symlink_record, _ = invoke(
            symlink_target, create_symlink, valid_provenance=False)

        # Given a new regular stage, when approval publishes it, then the
        # supervisor retains the source path because ownership is unverified.
        approved_target = root / "approved.json"
        approved_bytes = b"approved candidate\n"
        approved_code, approved_record, approved_stage = invoke(
            approved_target,
            lambda: write_stage(
                candidate(approved_target, "approved"), approved_bytes),
        )

        # Given user data poised to replace an inspected stage, when cleanup
        # reaches unlink, then the replacement must not be deleted.
        swap_stage = write_stage(root / "swap-stage", b"stage data\n")
        swap_user = write_stage(root / "swap-user", b"user data\n")
        original_unlink = stage_support.os.unlink

        def swap_before_unlink(path: str, *, dir_fd: int | None = None) -> None:
            if path == swap_stage.name and dir_fd is not None:
                original_unlink(path, dir_fd=dir_fd)
                os.rename(
                    swap_user.name, swap_stage.name,
                    src_dir_fd=dir_fd, dst_dir_fd=dir_fd)
            original_unlink(path, dir_fd=dir_fd)

        stage_support.os.unlink = swap_before_unlink
        try:
            swap_cleanup = supervisor.cleanup_stage(swap_stage)
        finally:
            stage_support.os.unlink = original_unlink

        budget_artifact = budget_record["artifact"]
        provenance_artifact = provenance_record["artifact"]
        assert isinstance(budget_artifact, dict)
        assert isinstance(provenance_artifact, dict)
        checks = [
            check(budget_code == 1
                  and budget_record.get("eligibility")
                  == "ineligible_budget_exceeded"
                  and budget_stage.exists()
                  and budget_stage.read_bytes() == budget_bytes
                  and cleanup(budget_record) == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  }
                  and "file_sha256" not in budget_artifact
                  and budget_artifact.get("rejection")
                  == "ineligible_budget_exceeded",
                  "late budget rejection retains stage without reading it"),
            check(provenance_code == 1
                  and provenance_record.get("eligibility")
                  == "ineligible_provenance"
                  and provenance_stage.exists()
                  and provenance_stage.read_bytes() == provenance_bytes
                  and cleanup(provenance_record).get("status") == "retained"
                  and cleanup(provenance_record).get("ownership")
                  == "unverified"
                  and "file_sha256" not in provenance_artifact,
                  "provenance rejection retains stage without reading it"),
            check(preexisting_stage.read_bytes() == b"user stage\n"
                  and cleanup(preexisting_record).get("status") == "retained",
                  "preexisting candidate-like user data is retained"),
            check(user_data.read_text() == "preserve me"
                  and cleanup(outside_record).get("status") == "retained"
                  and os.path.lexists(symlink_stage)
                  and cleanup(symlink_record).get("status") == "retained",
                  "outside and symlink forgeries are retained without touching user data"),
            check(approved_code == 0
                  and approved_target.read_bytes() == approved_bytes
                  and approved_stage.exists()
                  and approved_stage.read_bytes() == approved_bytes
                  and cleanup(approved_record) == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "approved publication is no-overwrite and retains its stage"),
            check(swap_user.exists()
                  and swap_user.read_bytes() == b"user data\n"
                  and swap_stage.exists()
                  and swap_stage.read_bytes() == b"stage data\n"
                  and swap_cleanup == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "stat-to-unlink replacement cannot delete user data"),
        ]
    return 1 if any(checks) else 0


def write_stage(path: Path, content: bytes) -> Path:
    path.write_bytes(content)
    path.chmod(0o444)
    return path


if __name__ == "__main__":
    raise SystemExit(main())
