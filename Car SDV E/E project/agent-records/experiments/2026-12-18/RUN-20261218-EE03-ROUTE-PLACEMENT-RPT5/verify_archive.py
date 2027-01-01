#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline verify_archive.py

from __future__ import annotations

import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Final

ROUTE_NAME: Final[re.Pattern[str]] = re.compile(
    r"ee-route-(sparse|dense)-n(2|4|6)-r([1-5])-20261218\.jsonl"
)
PLACEMENT_NAME: Final[re.Pattern[str]] = re.compile(
    r"ee-placement-r([1-5])-20261218\.jsonl"
)
PRIVATE_MARKERS: Final[tuple[str, ...]] = (
    "/" + "home/", "/" + "tmp/", "/" + "Users/", "juny" + "eong"
)


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    bundle = Path(__file__).resolve().parent
    manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    config = json.loads((bundle / "config.json").read_text(encoding="utf-8"))
    source_metadata = json.loads(
        (bundle / "source_metadata.json").read_text(encoding="utf-8")
    )
    if manifest["source_run_count"] != 35 or config["source_run_count"] != 35:
        raise RuntimeError("expected 35 source runs")

    raw_paths = sorted((bundle / "raw").glob("*.jsonl"))
    route_paths = [path for path in raw_paths if ROUTE_NAME.fullmatch(path.name)]
    placement_paths = [path for path in raw_paths if PLACEMENT_NAME.fullmatch(path.name)]
    if len(raw_paths) != 35 or len(route_paths) != 30 or len(placement_paths) != 5:
        raise RuntimeError("raw archive must contain 30 routing and 5 placement files")

    artifacts = manifest["artifacts"]
    if len({item["path"] for item in artifacts}) != len(artifacts):
        raise RuntimeError("manifest contains duplicate artifact paths")
    for item in artifacts:
        path = bundle / item["path"]
        if not path.is_file() or digest(path) != item["sha256"]:
            raise RuntimeError(f"artifact checksum mismatch: {item['path']}")

    source_files = source_metadata["files"]
    if len(source_files) != 35 or not all(
        item["source_archive_byte_match"]
        and item["source_sha256"] == item["archive_sha256"]
        and digest(bundle / item["archived_path"]) == item["archive_sha256"]
        for item in source_files
    ):
        raise RuntimeError("source/archive integrity metadata mismatch")

    completed = subprocess.run(
        [sys.executable, str(bundle / "analyze.py")],
        cwd=bundle,
        check=True,
        capture_output=True,
    )
    if completed.stdout != (bundle / "analysis.json").read_bytes():
        raise RuntimeError("analysis.json is not deterministic analyzer output")

    for path in bundle.rglob("*"):
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        marker = next((value for value in PRIVATE_MARKERS if value in text), None)
        if marker is not None:
            raise RuntimeError(f"private path marker {marker!r} in {path.relative_to(bundle)}")

    print("PASS: 35 raw files, artifact checksums, deterministic analysis, and privacy scan")


if __name__ == "__main__":
    main()
