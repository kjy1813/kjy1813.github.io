from __future__ import annotations

from dataclasses import dataclass
from enum import StrEnum
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
from time import perf_counter_ns
from typing import Callable, TypeAlias, TypeVar

from mapping_milp_model import JsonValue


Record: TypeAlias = dict[str, JsonValue]
Result = TypeVar("Result")


@dataclass(frozen=True, slots=True)
class Stage:
    name: str
    started_ns: int
    finished_ns: int

    def record(self, origin_ns: int) -> Record:
        return {
            "name": self.name,
            "started_offset_ns": self.started_ns - origin_ns,
            "finished_offset_ns": self.finished_ns - origin_ns,
            "elapsed_ns": self.finished_ns - self.started_ns,
        }


@dataclass(frozen=True, slots=True)
class Invocation:
    command: tuple[str, ...]
    return_code: int
    record: Record | None
    stderr: str


@dataclass(frozen=True, slots=True)
class FileIdentity:
    path: Path
    sha256: str

    def record(self) -> Record:
        return {"path": str(self.path), "sha256": self.sha256}


@dataclass(frozen=True, slots=True)
class ComparatorProcessError(Exception):
    detail: str
    publication_status: ArtifactPublicationStatus | None = None

    def __str__(self) -> str:
        return self.detail


class ArtifactPublicationStatus(StrEnum):
    NOT_PUBLISHED = "not_published"
    MAY_EXIST = "may_exist"


def timed(stages: list[Stage], name: str,
          operation: Callable[[], Result]) -> Result:
    started_ns = perf_counter_ns()
    result = operation()
    stages.append(Stage(name, started_ns, perf_counter_ns()))
    return result


def invoke(command: list[str]) -> Invocation:
    try:
        completed = subprocess.run(
            command, check=False, capture_output=True, text=True)
    except OSError as error:
        raise ComparatorProcessError(detail=str(error)) from error
    record: Record | None = None
    if completed.stdout:
        try:
            decoded: JsonValue = json.loads(completed.stdout)
        except json.JSONDecodeError:
            decoded = None
        if isinstance(decoded, dict):
            record = decoded
    return Invocation(
        tuple(command), completed.returncode, record, completed.stderr)


def hash_file(path: Path) -> FileIdentity:
    resolved = path.resolve(strict=True)
    digest = sha256()
    try:
        with resolved.open("rb") as source:
            while block := source.read(1024 * 1024):
                digest.update(block)
    except OSError as error:
        raise ComparatorProcessError(
            detail=f"cannot hash executable or module: {path}") from error
    return FileIdentity(resolved, digest.hexdigest())


def command_files(command: list[str]) -> tuple[FileIdentity, ...]:
    identities: list[FileIdentity] = []
    for token in command[:2]:
        candidate = Path(token)
        if candidate.is_file():
            identity = hash_file(candidate)
            if all(existing.path != identity.path for existing in identities):
                identities.append(identity)
    return tuple(identities)


def serialize(record: Record) -> bytes:
    return (json.dumps(record, sort_keys=True, separators=(",", ":"))
            + "\n").encode("ascii")


def atomic_write(path: Path, content: bytes) -> None:
    parent = temporary = -1
    linked = False
    close_failed = False
    try:
        parent = os.open(
            path.parent,
            os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        temporary = os.open(
            ".", os.O_RDWR | os.O_TMPFILE | os.O_CLOEXEC, 0o600,
            dir_fd=parent)
        remaining = memoryview(content)
        while remaining:
            remaining = remaining[os.write(temporary, remaining):]
        os.fchmod(temporary, 0o400)
        os.fsync(temporary)
        owned = os.fstat(temporary)
        os.link(
            f"/proc/self/fd/{temporary}", path.name,
            dst_dir_fd=parent, follow_symlinks=True)
        linked = True
        published = os.stat(
            path.name, dir_fd=parent, follow_symlinks=False)
        if (published.st_dev, published.st_ino) != \
                (owned.st_dev, owned.st_ino):
            raise OSError("published artifact identity changed")
        os.fsync(parent)
    except OSError as error:
        detail = "artifact may exist" if linked else \
            "cannot atomically write artifact"
        status = ArtifactPublicationStatus.MAY_EXIST if linked else \
            ArtifactPublicationStatus.NOT_PUBLISHED
        raise ComparatorProcessError(
            detail=detail, publication_status=status) from error
    finally:
        for descriptor in (temporary, parent):
            if descriptor >= 0:
                try:
                    os.close(descriptor)
                except OSError:
                    close_failed = True
    if close_failed:
        detail = "artifact may exist" if linked else \
            "artifact descriptor close failed"
        status = ArtifactPublicationStatus.MAY_EXIST if linked else \
            ArtifactPublicationStatus.NOT_PUBLISHED
        raise ComparatorProcessError(
            detail=detail, publication_status=status)


def late_path(path: Path) -> Path:
    return path.with_name(f"{path.name}.late.raw")


def stage_path(path: Path) -> Path:
    return path.with_name(
        f".{path.name}.candidate.{os.getpid()}.{perf_counter_ns()}")


def valid_stage_path(target: Path, staged: Path) -> bool:
    prefix = f".{target.name}.candidate."
    return staged.parent == target.parent and staged.name.startswith(prefix)


def path_entry_exists(path: Path) -> bool:
    try:
        path.lstat()
    except FileNotFoundError:
        return False
    except OSError as error:
        raise ComparatorProcessError(
            detail=f"cannot inspect artifact path: {path}") from error
    return True


def publish_no_replace(staged: Path, target: Path) -> None:
    try:
        os.link(staged, target)
    except FileExistsError as error:
        raise ComparatorProcessError(detail="artifact target already exists") from error
