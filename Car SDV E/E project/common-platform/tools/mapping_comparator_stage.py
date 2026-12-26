from __future__ import annotations

from dataclasses import dataclass
from hashlib import sha256
import os
from pathlib import Path
import stat
from types import TracebackType

from mapping_comparator_process import (
    ComparatorProcessError,
    Record,
    valid_stage_path,
)


def _close_descriptors(*descriptors: int) -> str | None:
    failures: list[str] = []
    for descriptor in descriptors:
        try:
            os.close(descriptor)
        except OSError as error:
            failures.append(str(error))
    return "; ".join(failures) if failures else None


@dataclass(frozen=True, slots=True)
class StageSnapshot:
    target: Path
    existing_names: frozenset[str]


@dataclass(frozen=True, slots=True)
class InspectedStage:
    path: Path
    descriptor: int
    parent_descriptor: int
    device: int
    inode: int
    sha256: str

    def __enter__(self) -> InspectedStage:
        return self

    def close(self) -> str | None:
        return _close_descriptors(self.descriptor, self.parent_descriptor)

    def __exit__(self, _error_type: type[BaseException] | None,
                 _error: BaseException | None,
                 _traceback: TracebackType | None) -> None:
        detail = self.close()
        if detail is not None:
            raise ComparatorProcessError(
                detail=f"descriptor close failed: {detail}")


@dataclass(frozen=True, slots=True)
class RetainedStage:
    reason: str
    detail: str | None = None


@dataclass(frozen=True, slots=True)
class PublicationCapabilityUnavailable:
    detail: str


@dataclass(frozen=True, slots=True)
class CanonicalMayExistError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


StageInspection = (
    InspectedStage | PublicationCapabilityUnavailable | RetainedStage)


def stage_snapshot(target: Path) -> StageSnapshot:
    prefix = f".{target.name}.candidate."
    try:
        names = frozenset(
            entry.name for entry in os.scandir(target.parent)
            if entry.name.startswith(prefix))
    except FileNotFoundError:
        names = frozenset()
    return StageSnapshot(target, names)


def _inspect_regular_stage(staged: Path) -> StageInspection:
    try:
        parent_descriptor = os.open(
            staged.parent,
            os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        return RetainedStage("inspection_error", str(error))
    try:
        before = os.stat(
            staged.name, dir_fd=parent_descriptor, follow_symlinks=False)
    except OSError as error:
        os.close(parent_descriptor)
        return RetainedStage("inspection_error", str(error))
    if not stat.S_ISREG(before.st_mode):
        os.close(parent_descriptor)
        return RetainedStage("not_regular_file")
    if before.st_nlink != 1:
        os.close(parent_descriptor)
        return RetainedStage("multiple_hard_links")
    if before.st_mode & 0o222:
        os.close(parent_descriptor)
        return RetainedStage("not_immutable")
    try:
        descriptor = os.open(
            staged.name, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=parent_descriptor)
    except OSError as error:
        os.close(parent_descriptor)
        return RetainedStage("inspection_error", str(error))
    try:
        opened = os.fstat(descriptor)
    except OSError as error:
        close_error = _close_descriptors(descriptor, parent_descriptor)
        detail = str(error)
        if close_error is not None:
            detail = f"{detail}; descriptor close failed: {close_error}"
        return RetainedStage("inspection_error", detail)
    if ((opened.st_dev, opened.st_ino) != (before.st_dev, before.st_ino)
            or not stat.S_ISREG(opened.st_mode)):
        os.close(descriptor)
        os.close(parent_descriptor)
        return RetainedStage("identity_changed")
    try:
        owned_descriptor = os.open(
            ".", os.O_RDWR | os.O_TMPFILE | os.O_CLOEXEC, 0o600,
            dir_fd=parent_descriptor)
    except OSError as error:
        close_error = _close_descriptors(descriptor, parent_descriptor)
        detail = str(error)
        if close_error is not None:
            detail = f"{detail}; descriptor close failed: {close_error}"
        return PublicationCapabilityUnavailable(detail)
    try:
        digest = sha256()
        while block := os.read(descriptor, 1024 * 1024):
            digest.update(block)
            remaining = memoryview(block)
            while remaining:
                remaining = remaining[os.write(owned_descriptor, remaining):]
        os.fchmod(owned_descriptor, 0o400)
        os.fsync(owned_descriptor)
        owned = os.fstat(owned_descriptor)
    except OSError as error:
        os.close(owned_descriptor)
        os.close(descriptor)
        os.close(parent_descriptor)
        return RetainedStage("inspection_error", str(error))
    os.close(descriptor)
    return InspectedStage(
        staged, owned_descriptor, parent_descriptor,
        owned.st_dev, owned.st_ino, digest.hexdigest())


def inspect_stage(snapshot: StageSnapshot, staged: Path) -> StageInspection:
    if not valid_stage_path(snapshot.target, staged):
        return RetainedStage("path_outside_stage_namespace")
    if staged.name in snapshot.existing_names:
        return RetainedStage("preexisting_path")
    return _inspect_regular_stage(staged)


def cleanup_stage(_staged: Path) -> Record:
    return {
        "status": "retained",
        "ownership": "unverified",
        "reason": "ownership_unverified",
    }


def publish_inspected_no_replace(
        inspected: InspectedStage, target: Path) -> None:
    if target.parent != inspected.path.parent:
        raise ComparatorProcessError(
            detail="artifact target is outside pinned stage directory")
    source = f"/proc/self/fd/{inspected.descriptor}"
    linked = False
    link_error: str | None = None
    post_link_error: str | None = None
    try:
        os.link(
            source, target.name,
            dst_dir_fd=inspected.parent_descriptor,
            follow_symlinks=True)
        linked = True
    except FileExistsError as error:
        link_error = "artifact target already exists"
    except OSError as error:
        link_error = "safe descriptor publication unavailable"
    if linked:
        try:
            published = os.stat(
                target.name, dir_fd=inspected.parent_descriptor,
                follow_symlinks=False)
        except OSError as error:
            post_link_error = (
                f"canonical post-link verification failed: {error}")
        else:
            if ((published.st_dev, published.st_ino)
                    != (inspected.device, inspected.inode)
                    or not stat.S_ISREG(published.st_mode)):
                post_link_error = "canonical post-link identity changed"
    close_error = inspected.close()
    if linked and (post_link_error is not None or close_error is not None):
        details = [
            detail for detail in (post_link_error, close_error)
            if detail is not None]
        raise CanonicalMayExistError(detail="; ".join(details))
    if link_error is not None:
        detail = link_error
        if close_error is not None:
            detail = f"{detail}; descriptor close failed: {close_error}"
        raise ComparatorProcessError(detail=detail)
