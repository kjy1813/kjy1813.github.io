from __future__ import annotations

import os
from pathlib import Path
import stat

from mapping_comparator_receipt_model import ReceiptError


def close_descriptors(*descriptors: int) -> bool:
    failed = False
    for descriptor in descriptors:
        if descriptor < 0:
            continue
        try:
            os.close(descriptor)
        except OSError:
            failed = True
    return failed


def open_parent(path: Path) -> int:
    try:
        return os.open(
            path.parent,
            os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise ReceiptError("parent_directory_unavailable") from error


def open_regular(parent: int, name: str, *, immutable: bool) -> int:
    descriptor = -1
    try:
        before = os.stat(name, dir_fd=parent, follow_symlinks=False)
        if not stat.S_ISREG(before.st_mode):
            raise ReceiptError("pair_entry_not_regular_file")
        descriptor = os.open(
            name,
            os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=parent)
        opened = os.fstat(descriptor)
    except ReceiptError:
        raise
    except OSError as error:
        close_descriptors(descriptor)
        raise ReceiptError("pair_entry_unavailable") from error
    if (before.st_dev, before.st_ino) != (opened.st_dev, opened.st_ino) or \
            not stat.S_ISREG(opened.st_mode) or opened.st_nlink != 1 or \
            immutable and bool(opened.st_mode & 0o222):
        close_descriptors(descriptor)
        raise ReceiptError("pair_entry_not_unique_immutable_regular_file")
    return descriptor
