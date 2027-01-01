#!/usr/bin/env python3

from __future__ import annotations

import errno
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

import mapping_comparator_stage as stage_support  # noqa: E402
import mapping_comparator_supervisor as supervisor  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


Record: TypeAlias = dict[str, JsonValue]
Controller: TypeAlias = Callable[
    [list[str]], subprocess.CompletedProcess[str]]


def arguments(target: Path) -> list[str]:
    return [
        "--provider", str(target.parent / "unused-provider"),
        "--method", "greedy", "--budget-ms", "5000",
        "--artifact", str(target), "--fixture", "sized",
        "--objective", "nominal",
    ]


def invoke(target: Path, controller: Controller) -> tuple[int, Record]:
    original_controller = supervisor._controller
    supervisor._controller = controller
    try:
        return supervisor.run(arguments(target))
    finally:
        supervisor._controller = original_controller


def controller(stage: Path, content: bytes) -> Controller:
    def run(_arguments: list[str]) -> subprocess.CompletedProcess[str]:
        stage.write_bytes(content)
        stage.chmod(0o444)
        source = Path(supervisor.__file__).resolve()
        record: Record = {
            "schema_version": 2,
            "record_type": "mapping_comparator_result",
            "eligibility": "candidate_approved",
            "artifact": {
                "status": "approved_staging",
                "staged_path": str(stage),
                "sha256": sha256(content).hexdigest(),
            },
            "provenance": {"files": [{
                "path": str(source),
                "sha256": sha256(source.read_bytes()).hexdigest(),
            }]},
            "timing": {"elapsed_ns": 1},
        }
        return subprocess.CompletedProcess(
            args=[], returncode=0, stdout=json.dumps(record), stderr="")

    return run


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given a stage overwritten in place after verification, when published,
        # then canonical bytes remain the independently copied verified bytes.
        target = root / "independent.json"
        stage = root / ".independent.json.candidate.test"
        verified_bytes = b"verified bytes\n"
        overwritten_bytes = b"overwritten in place\n"
        original_inspect = supervisor.inspect_stage

        def inspect_then_overwrite(
                snapshot: stage_support.StageSnapshot,
                staged: Path) -> stage_support.StageInspection:
            inspection = original_inspect(snapshot, staged)
            if isinstance(inspection, stage_support.InspectedStage):
                staged.chmod(0o644)
                staged.write_bytes(overwritten_bytes)
                staged.chmod(0o444)
            return inspection

        supervisor.inspect_stage = inspect_then_overwrite
        try:
            code, record = invoke(target, controller(stage, verified_bytes))
        finally:
            supervisor.inspect_stage = original_inspect

        target_before_later_write = target.read_bytes()
        independent_inodes = target.stat().st_ino != stage.stat().st_ino
        stage.chmod(0o644)
        stage.write_bytes(b"later stage write\n")
        stage.chmod(0o444)

        # Given a successful no-overwrite link whose postcheck fails, when
        # reported, then the result says canonical_may_exist rather than rejected.
        uncertain_target = root / "uncertain.json"
        uncertain_stage = root / ".uncertain.json.candidate.test"
        uncertain_bytes = b"linked before postcheck failure\n"
        replacement_bytes = b"concurrent replacement target\n"
        original_stat = stage_support.os.stat

        def replace_target_before_postcheck(
                path: str | bytes | os.PathLike[str], *,
                dir_fd: int | None = None,
                follow_symlinks: bool = True) -> os.stat_result:
            if path == uncertain_target.name and dir_fd is not None:
                uncertain_target.unlink()
                uncertain_target.write_bytes(replacement_bytes)
            return original_stat(
                path, dir_fd=dir_fd, follow_symlinks=follow_symlinks)

        stage_support.os.stat = replace_target_before_postcheck
        try:
            uncertain_code, uncertain = invoke(
                uncertain_target,
                controller(uncertain_stage, uncertain_bytes))
        finally:
            stage_support.os.stat = original_stat

        # Given anonymous inode creation is unsupported, when preparation runs,
        # then the exact capability error is a runner failure, not provenance.
        capability_target = root / "capability.json"
        capability_stage = root / ".capability.json.candidate.test"
        capability_bytes = b"capability failure stage\n"
        capability_error = OSError(
            errno.EOPNOTSUPP, "injected O_TMPFILE unsupported")
        original_open = stage_support.os.open

        def unsupported_tmpfile(
                path: str | bytes | os.PathLike[str], flags: int,
                mode: int = 0o777, *, dir_fd: int | None = None) -> int:
            if flags & os.O_TMPFILE == os.O_TMPFILE:
                raise OSError(
                    errno.EOPNOTSUPP, "injected O_TMPFILE unsupported")
            return original_open(path, flags, mode, dir_fd=dir_fd)

        stage_support.os.open = unsupported_tmpfile
        try:
            capability_code, capability = invoke(
                capability_target,
                controller(capability_stage, capability_bytes))
        finally:
            stage_support.os.open = original_open

        # Given publication succeeds and the first descriptor close fails, when
        # resources close, then both closes run and canonical remains uncertain.
        close_target = root / "close.json"
        close_stage = root / ".close.json.candidate.test"
        close_bytes = b"linked before close failure\n"
        original_publish = supervisor.publish_inspected_no_replace
        original_close = stage_support.os.close
        close_descriptors: list[int] = []
        close_attempts: list[int] = []

        def observe_publish(
                inspected: stage_support.InspectedStage,
                publication_target: Path) -> None:
            close_descriptors.extend((
                inspected.descriptor, inspected.parent_descriptor))
            original_publish(inspected, publication_target)

        def fail_first_close(descriptor: int) -> None:
            close_attempts.append(descriptor)
            original_close(descriptor)
            if close_descriptors and descriptor == close_descriptors[0]:
                raise OSError(errno.EIO, "injected descriptor close failure")

        supervisor.publish_inspected_no_replace = observe_publish
        stage_support.os.close = fail_first_close
        close_code = -1
        close_record: Record = {}
        close_error_escaped = False
        try:
            close_code, close_record = invoke(
                close_target, controller(close_stage, close_bytes))
        except OSError:
            close_error_escaped = True
        finally:
            supervisor.publish_inspected_no_replace = original_publish
            stage_support.os.close = original_close
            if (len(close_descriptors) == 2
                    and close_descriptors[1] not in close_attempts):
                original_close(close_descriptors[1])

        artifact = record["artifact"]
        uncertain_artifact = uncertain["artifact"]
        capability_artifact = capability["artifact"]
        close_artifact = close_record.get("artifact")
        assert isinstance(artifact, dict)
        assert isinstance(uncertain_artifact, dict)
        assert isinstance(capability_artifact, dict)
        checks = [
            check(code == 0
                  and target_before_later_write == verified_bytes
                  and target.read_bytes() == verified_bytes
                  and independent_inodes
                  and artifact.get("file_sha256")
                  == sha256(verified_bytes).hexdigest(),
                  "canonical is an independent inode with verified bytes"),
            check(uncertain_code == 2
                  and uncertain_target.read_bytes() == replacement_bytes
                  and uncertain.get("eligibility") == "canonical_may_exist"
                  and uncertain_artifact.get("status")
                  == "canonical_may_exist"
                  and uncertain_artifact.get("path") == str(uncertain_target)
                  and "file_sha256" not in uncertain_artifact
                  and uncertain_artifact.get("attempted_sha256")
                  == sha256(uncertain_bytes).hexdigest()
                  and uncertain_artifact.get("cleanup") == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "post-link failure reports canonical_may_exist honestly"),
            check(capability_code == 2
                  and not capability_target.exists()
                  and capability_stage.read_bytes() == capability_bytes
                  and capability.get("eligibility")
                  == "ineligible_runner_error"
                  and capability.get("detail") == str(capability_error)
                  and capability_artifact.get("publication") == {
                      "status": "capability_unavailable",
                      "reason": "anonymous_inode_unavailable",
                      "detail": str(capability_error),
                  },
                  "O_TMPFILE failure preserves capability and OS detail"),
            check(close_code == 2
                  and not close_error_escaped
                  and len(close_descriptors) == 2
                  and all(value in close_attempts for value in close_descriptors)
                  and close_target.read_bytes() == close_bytes
                  and close_record.get("eligibility")
                  == "canonical_may_exist"
                  and isinstance(close_artifact, dict)
                  and close_artifact.get("status") == "canonical_may_exist"
                  and close_artifact.get("status") != "not_created"
                  and "file_sha256" not in close_artifact
                  and close_artifact.get("attempted_sha256")
                  == sha256(close_bytes).hexdigest(),
                  "post-link close failure closes both and remains uncertain"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
