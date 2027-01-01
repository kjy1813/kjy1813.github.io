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
sys.path.insert(0, str(TOOLS))

import mapping_comparator_stage as stage_support  # noqa: E402
import mapping_comparator_supervisor as supervisor  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


Record: TypeAlias = dict[str, JsonValue]
Controller: TypeAlias = Callable[
    [list[str]], subprocess.CompletedProcess[str]]


def arguments(target: Path) -> list[str]:
    return [
        "--provider", str(target.parent / "unused-provider"),
        "--method", "greedy",
        "--budget-ms", "5000",
        "--artifact", str(target),
        "--fixture", "sized",
        "--objective", "nominal",
    ]


def invoke(target: Path, controller: Controller) -> tuple[int, Record]:
    original_controller = supervisor._controller
    supervisor._controller = controller
    try:
        return supervisor.run(arguments(target))
    finally:
        supervisor._controller = original_controller


def completed(record: Record, return_code: int = 0) -> subprocess.CompletedProcess[str]:
    record.setdefault("schema_version", 2)
    record.setdefault("record_type", "mapping_comparator_result")
    return subprocess.CompletedProcess(
        args=[], returncode=return_code,
        stdout=json.dumps(record), stderr="")


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given approved bytes whose pathname is swapped after inspection, when
        # publication runs, then it cannot publish replacement bytes.
        approved_target = root / "approved.json"
        approved_stage = root / ".approved.json.candidate.swap"
        approved_saved = root / "approved-inspected"
        approved_bytes = b"approved bytes\n"
        replacement_bytes = b"replacement bytes\n"

        def approved_controller(_arguments: list[str]) -> subprocess.CompletedProcess[str]:
            write_stage(approved_stage, approved_bytes)
            source = Path(supervisor.__file__).resolve()
            return completed({
                "eligibility": "candidate_approved",
                "artifact": {
                    "status": "approved_staging",
                    "staged_path": str(approved_stage),
                    "sha256": sha256(approved_bytes).hexdigest(),
                },
                "provenance": {"files": [{
                    "path": str(source),
                    "sha256": sha256(source.read_bytes()).hexdigest(),
                }]},
                "timing": {"elapsed_ns": 1},
            })

        original_inspect = supervisor.inspect_stage

        def inspect_then_swap(snapshot: stage_support.StageSnapshot,
                              staged: Path) -> stage_support.StageInspection:
            inspection = original_inspect(snapshot, staged)
            if isinstance(inspection, stage_support.InspectedStage):
                staged.rename(approved_saved)
                write_stage(staged, replacement_bytes)
            return inspection

        supervisor.inspect_stage = inspect_then_swap
        try:
            approved_code, approved_record = invoke(
                approved_target, approved_controller)
        finally:
            supervisor.inspect_stage = original_inspect

        unavailable_target = root / "unavailable.json"
        unavailable_stage = root / ".unavailable.json.candidate.test"
        unavailable_bytes = b"retained when fd publication is unavailable\n"

        def unavailable_controller(
                _arguments: list[str]) -> subprocess.CompletedProcess[str]:
            write_stage(unavailable_stage, unavailable_bytes)
            source = Path(supervisor.__file__).resolve()
            return completed({
                "eligibility": "candidate_approved",
                "artifact": {
                    "status": "approved_staging",
                    "staged_path": str(unavailable_stage),
                    "sha256": sha256(unavailable_bytes).hexdigest(),
                },
                "provenance": {"files": [{
                    "path": str(source),
                    "sha256": sha256(source.read_bytes()).hexdigest(),
                }]},
                "timing": {"elapsed_ns": 1},
            })

        original_link = stage_support.os.link

        def unavailable_link(
                _source: str, _target: str, *,
                dst_dir_fd: int | None = None,
                follow_symlinks: bool = True) -> None:
            del dst_dir_fd, follow_symlinks
            raise OSError(errno.EXDEV, "descriptor linking unavailable")

        stage_support.os.link = unavailable_link
        try:
            unavailable_code, unavailable_record = invoke(
                unavailable_target, unavailable_controller)
        finally:
            stage_support.os.link = original_link

        # Given an already rejected record naming arbitrary user data, when the
        # rejection is recorded, then the path is retained without open or unlink.
        unknown = root / "unknown-user-data"
        unknown_bytes = b"do not read or remove\n"
        write_stage(unknown, unknown_bytes)

        def rejected_controller(_arguments: list[str]) -> subprocess.CompletedProcess[str]:
            return completed({
                "eligibility": "ineligible_provenance",
                "artifact": {"staged_path": str(unknown)},
                "provenance": {"files": []},
                "timing": {"elapsed_ns": 1},
            }, 1)

        opened_unknown = 0
        unlink_calls = 0
        original_open = stage_support.os.open
        original_unlink = stage_support.os.unlink

        def track_open(path: str | bytes | os.PathLike[str], flags: int,
                       mode: int = 0o777, *, dir_fd: int | None = None) -> int:
            nonlocal opened_unknown
            if os.fspath(path) == str(unknown):
                opened_unknown += 1
            return original_open(path, flags, mode, dir_fd=dir_fd)

        def track_unlink(path: str | bytes | os.PathLike[str], *,
                         dir_fd: int | None = None) -> None:
            nonlocal unlink_calls
            unlink_calls += 1
            original_unlink(path, dir_fd=dir_fd)

        stage_support.os.open = track_open
        stage_support.os.unlink = track_unlink
        try:
            rejected_code, rejected_record = invoke(
                root / "rejected.json", rejected_controller)
        finally:
            stage_support.os.open = original_open
            stage_support.os.unlink = original_unlink

        rejected_artifact = rejected_record["artifact"]
        approved_artifact = approved_record["artifact"]
        assert isinstance(rejected_artifact, dict)
        assert isinstance(approved_artifact, dict)
        publication_is_safe = (
            approved_code == 0
            and approved_target.read_bytes() == approved_bytes
            and approved_artifact.get("file_sha256")
            == sha256(approved_bytes).hexdigest()
        ) or (
            approved_code == 2
            and not approved_target.exists()
            and approved_artifact.get("cleanup") == {
                "status": "retained",
                "ownership": "unverified",
                "reason": "ownership_unverified",
            }
        )
        checks = [
            check(publication_is_safe
                  and approved_saved.read_bytes() == approved_bytes
                  and approved_stage.read_bytes() == replacement_bytes
                  and approved_code in (0, 2),
                  "publication is bound to inspected bytes or fails closed"),
            check(unavailable_code == 2
                  and not unavailable_target.exists()
                  and unavailable_stage.read_bytes() == unavailable_bytes
                  and unavailable_record.get("eligibility")
                  == "ineligible_runner_error"
                  and unavailable_record.get("detail")
                  == "safe descriptor publication unavailable"
                  and unavailable_record["artifact"].get("cleanup") == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "unavailable FD publication fails closed and retains stage"),
            check(rejected_code == 1
                  and opened_unknown == 0
                  and unlink_calls == 0
                  and unknown.read_bytes() == unknown_bytes
                  and "file_sha256" not in rejected_artifact
                  and rejected_artifact.get("cleanup") == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "rejection retains unknown path without reading or unlinking"),
        ]
    return 1 if any(checks) else 0


def write_stage(path: Path, content: bytes) -> Path:
    path.write_bytes(content)
    path.chmod(0o444)
    return path


if __name__ == "__main__":
    raise SystemExit(main())
