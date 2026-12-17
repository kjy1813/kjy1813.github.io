#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline verify_archive.py [SOURCE_DIRECTORY]

from __future__ import annotations

import hashlib
import json
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Final

PRIVATE_MARKERS: Final[tuple[str, ...]] = (
    "/" + "home/",
    "/" + "tmp/",
    "/" + "Users/",
    "juny" + "eong",
)


@dataclass(frozen=True, slots=True)
class ArchiveError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    if len(sys.argv) > 2:
        raise ArchiveError("usage: verify_archive.py [SOURCE_DIRECTORY]")
    bundle = Path(__file__).resolve().parent
    manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    source_metadata = json.loads(
        (bundle / "source_metadata.json").read_text(encoding="utf-8")
    )
    raw_paths = sorted((bundle / "raw").glob("*.jsonl"))
    failed_path = bundle / "failed" / "ee-fullmap-sparse-n2-r1-20261218.jsonl"
    if len(raw_paths) != 30 or not failed_path.is_file() or failed_path.stat().st_size != 0:
        raise ArchiveError(
            "archive must contain 30 successful files and empty failed stdout"
        )

    artifacts = manifest["artifacts"]
    artifact_paths = [item["path"] for item in artifacts]
    if len(artifact_paths) != len(set(artifact_paths)):
        raise ArchiveError("manifest contains duplicate artifact paths")
    for item in artifacts:
        path = bundle / item["path"]
        if not path.is_file() or path.stat().st_size != item["size_bytes"]:
            raise ArchiveError(f"artifact size mismatch: {item['path']}")
        if digest(path) != item["sha256"]:
            raise ArchiveError(f"artifact checksum mismatch: {item['path']}")

    checksum_lines = (bundle / "sha256sums.txt").read_text(encoding="utf-8").splitlines()
    checksum_entries = {
        line[66:]: line[:64]
        for line in checksum_lines
        if len(line) >= 67 and line[64:66] == "  "
    }
    expected_checksums = {item["path"]: item["sha256"] for item in artifacts}
    if checksum_entries != expected_checksums:
        raise ArchiveError("checksum file and manifest artifact set differ")

    source_files = source_metadata["files"]
    successful = [
        item for item in source_files if item["attempt_status"] == "successful_output"
    ]
    if len(successful) != 30 or source_metadata["successful_byte_matches"] != 30:
        raise ArchiveError(
            "source metadata does not establish 30 successful byte matches"
        )
    if not all(
        item["source_archive_byte_match"]
        and item["source_sha256"] == item["archive_sha256"]
        and digest(bundle / item["archived_path"]) == item["archive_sha256"]
        for item in source_files
    ):
        raise ArchiveError("source/archive integrity metadata mismatch")

    if len(sys.argv) == 2:
        source_dir = Path(sys.argv[1])
        for item in source_files:
            source_path = source_dir / item["source_name"]
            if not source_path.is_file() or source_path.read_bytes() != (
                bundle / item["archived_path"]
            ).read_bytes():
                raise ArchiveError(
                    f"live source byte mismatch: {item['source_name']}"
                )

    completed = subprocess.run(
        [sys.executable, str(bundle / "analyze.py")],
        cwd=bundle,
        check=True,
        capture_output=True,
    )
    if completed.stdout != (bundle / "analysis.json").read_bytes():
        raise ArchiveError("analysis.json is not deterministic analyzer output")

    for path in bundle.rglob("*"):
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        marker = next((value for value in PRIVATE_MARKERS if value in text), None)
        if marker is not None:
            raise ArchiveError(
                f"private path marker {marker!r} in {path.relative_to(bundle)}"
            )

    live_source = " and 31 live source/archive byte checks" if len(sys.argv) == 2 else ""
    print(
        "PASS: 30 successful raw files, failed n2 stdout, checksums, "
        f"deterministic analysis, privacy scan{live_source}"
    )


if __name__ == "__main__":
    main()
