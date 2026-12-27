#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

import mapping_frozen_candidate as frozen
import mapping_comparator_process as process
from test_mapping_local_search_freeze import adapter_command, check, run_adapter


def publication_error(detail: str, status: str) -> process.ComparatorProcessError:
    return process.ComparatorProcessError(
        detail=detail,
        publication_status=process.ArtifactPublicationStatus(status))


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_frozen_candidate_safety.py PROVIDER",
              file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory(prefix="mapping-frozen-safety-") as directory:
        root = Path(directory)
        artifact = root / "candidate.json"
        initial = run_adapter(provider, artifact, 30_000)
        initial_bytes = artifact.read_bytes()
        collision = run_adapter(provider, artifact, 30_000)
        collision_preserved = (
            artifact.read_bytes() == initial_bytes
            and not any(path.name.startswith(f".{artifact.name}.")
                        for path in root.iterdir()))

        loaded = frozen.load_artifact(artifact)
        anonymous_target = root / "anonymous.json"
        original_unlink = Path.unlink
        unlink_called = False

        def forbidden_unlink(path: Path, *, missing_ok: bool = False) -> None:
            del path, missing_ok
            nonlocal unlink_called
            unlink_called = True
            raise AssertionError("artifact publication must not unlink a pathname")

        Path.unlink = forbidden_unlink
        try:
            frozen.write_artifact(anonymous_target, loaded)
        finally:
            Path.unlink = original_unlink
        anonymous_published = not unlink_called and anonymous_target.exists()

        original_atomic_write = getattr(frozen, "atomic_write", None)
        capability_failed_closed = False
        may_exist_preserved = False
        if original_atomic_write is not None:
            def unavailable(path: Path, content: bytes) -> None:
                del path, content
                raise publication_error(
                    "cannot atomically write artifact", "not_published")

            frozen.atomic_write = unavailable
            try:
                frozen.write_artifact(root / "unavailable.json", loaded)
            except frozen.ArtifactError as error:
                error_record = error.record()
                capability_failed_closed = (
                    str(error) == "cannot write frozen candidate artifact"
                    and error_record.get("artifact_publication_status")
                    == "not_published")
            finally:
                frozen.atomic_write = original_atomic_write

            def ambiguous(path: Path, content: bytes) -> None:
                del content
                raise publication_error(
                    f"artifact may exist at {path}", "may_exist")

            frozen.atomic_write = ambiguous
            try:
                frozen.write_artifact(root / "private-may-exist.json", loaded)
            except frozen.ArtifactError as error:
                error_record = error.record()
                may_exist_preserved = (
                    str(error) == "frozen candidate artifact may exist"
                    and error_record.get("artifact_publication_status")
                    == "may_exist"
                    and str(root) not in json.dumps(error_record))
            finally:
                frozen.atomic_write = original_atomic_write

        collision_target = root / "pre-link-collision.json"
        collision_target.write_bytes(b"preserve-collision\n")
        collision = run_adapter(provider, collision_target, 30_000)
        collision_record = json.loads(collision.stdout)
        collision_public = (
            collision.returncode == 2 and collision.stderr == ""
            and collision_target.read_bytes() == b"preserve-collision\n"
            and collision_record.get("artifact_publication_status")
            == "not_published"
            and str(root) not in collision.stdout)

        failure_runner = root / "post-link-failure-runner.py"
        failure_runner.write_text(
            "import sys\n"
            f"sys.path.insert(0, {str(TOOLS)!r})\n"
            "import mapping_comparator_process as process\n"
            "import mapping_frozen_candidate as frozen\n"
            "import mapping_local_search\n"
            "original = frozen.atomic_write\n"
            "def post_link(path, content):\n"
            "    original(path, content)\n"
            "    raise process.ComparatorProcessError(detail=f'artifact may exist at {path}', publication_status=process.ArtifactPublicationStatus.MAY_EXIST)\n"
            "frozen.atomic_write = post_link\n"
            "sys.argv = ['mapping_local_search.py', *sys.argv[1:]]\n"
            "raise SystemExit(mapping_local_search.main())\n")
        ambiguous_target = root / "post-link-ambiguous.json"
        ambiguous_cli = subprocess.run(
            [sys.executable, str(failure_runner),
             *adapter_command(provider, ambiguous_target, 30_000)[2:]],
            check=False, capture_output=True, text=True)
        ambiguous_record = json.loads(ambiguous_cli.stdout)
        ambiguous_public = (
            ambiguous_cli.returncode == 2 and ambiguous_cli.stderr == ""
            and ambiguous_target.exists()
            and ambiguous_record.get("artifact_publication_status") == "may_exist"
            and str(root) not in ambiguous_cli.stdout)

        original_fsync = process.os.fsync
        fsync_calls = 0

        def fail_parent_fsync(descriptor: int) -> None:
            nonlocal fsync_calls
            fsync_calls += 1
            if fsync_calls == 2:
                raise OSError("private parent fsync failure")
            original_fsync(descriptor)

        fsync_target = root / "fsync-ambiguous.json"
        process.os.fsync = fail_parent_fsync
        try:
            try:
                process.atomic_write(fsync_target, b"published\n")
            except process.ComparatorProcessError as error:
                fsync_may_exist = (
                    fsync_target.exists()
                    and error.publication_status
                    is process.ArtifactPublicationStatus.MAY_EXIST)
            else:
                fsync_may_exist = False
        finally:
            process.os.fsync = original_fsync

        original_close = process.os.close
        close_failed = False

        def fail_first_close(descriptor: int) -> None:
            nonlocal close_failed
            original_close(descriptor)
            if not close_failed:
                close_failed = True
                raise OSError("private descriptor close failure")

        close_target = root / "close-ambiguous.json"
        process.os.close = fail_first_close
        try:
            try:
                process.atomic_write(close_target, b"published\n")
            except process.ComparatorProcessError as error:
                close_may_exist = (
                    close_target.exists()
                    and error.publication_status
                    is process.ArtifactPublicationStatus.MAY_EXIST)
            else:
                close_may_exist = False
        finally:
            process.os.close = original_close

        symlink_target = root / "preserved-user-data.json"
        symlink_target.write_bytes(b"preserve-existing-user-data\n")
        symlink_artifact = root / "symlink.json"
        symlink_artifact.symlink_to(symlink_target)
        symlink_collision = run_adapter(provider, symlink_artifact, 30_000)
        symlink_preserved = (
            symlink_artifact.is_symlink()
            and symlink_target.read_bytes() == b"preserve-existing-user-data\n"
            and not any(path.name.startswith(f".{symlink_artifact.name}.")
                        for path in root.iterdir()))

    checks = [
        check(initial.returncode == 0 and collision.returncode == 2
              and collision_preserved,
              "standalone freeze refuses collisions and preserves existing bytes"),
        check(symlink_collision.returncode == 2 and symlink_preserved,
              "standalone freeze refuses symlink targets without modifying user data"),
        check(anonymous_published,
              "standalone freeze publishes anonymously without pathname unlink"),
        check(capability_failed_closed,
            "anonymous publication capability failure is a domain error"),
        check(may_exist_preserved,
              "frozen writer preserves sanitized may-exist classification"),
        check(collision_public,
              "CLI reports pre-link collision as not published without path leakage"),
        check(ambiguous_public,
              "CLI reports post-link ambiguity without claiming artifact absence"),
        check(fsync_may_exist and close_may_exist,
              "post-link fsync and close failures retain may-exist state"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
