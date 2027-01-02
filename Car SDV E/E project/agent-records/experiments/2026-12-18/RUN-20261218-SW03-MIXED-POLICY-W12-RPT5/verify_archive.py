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
from pathlib import Path
from typing import Final

import numpy as np

PRIVATE_PATH_MARKERS: Final[tuple[str, ...]] = tuple(
    "/" + directory + "/" for directory in ("tmp", "home", "workspace")
)
JSON_FILES: Final[tuple[str, ...]] = (
    "config.json",
    "source_metadata.json",
    "analysis.json",
    "manifest.json",
)


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    bundle = Path(__file__).resolve().parent
    documents = {
        name: json.loads((bundle / name).read_text(encoding="utf-8")) for name in JSON_FILES
    }
    metadata = documents["source_metadata.json"]
    manifest = documents["manifest.json"]
    source_runs = metadata["source_runs"]
    if len(source_runs) != 32 or metadata["run_count"] != 32:
        raise RuntimeError("source metadata must contain 32 runs")
    raw_files = tuple((bundle / "raw").glob("*.csv"))
    if len(raw_files) != 32:
        raise RuntimeError("archive must contain 32 raw CSVs")
    verified_sizes: list[int] = []
    for run in source_runs:
        original = run["original_checksums"]
        recorded = run["recorded_checksums"]
        if original["config_sha256"] != recorded["normalized_config_sha256"]:
            raise RuntimeError(f"config digest mismatch: {run['run_id']}")
        if original["config_sha256"] != recorded["config_sha256"]:
            raise RuntimeError(f"recorded config digest mismatch: {run['run_id']}")
        if original["result_sha256"] != recorded["result_sha256"]:
            raise RuntimeError(f"recorded result digest mismatch: {run['run_id']}")
        archived = bundle / run["archived_result_path"]
        if sha256(archived) != original["result_sha256"]:
            raise RuntimeError(f"archived result digest mismatch: {run['run_id']}")
        verified_sizes.append(archived.stat().st_size)
    for artifact in manifest["artifacts"]:
        path = bundle / artifact["path"]
        if sha256(path) != artifact["sha256"]:
            raise RuntimeError(f"artifact digest mismatch: {artifact['path']}")
    for name in ("config.json", "source_metadata.json", "manifest.json", "summary.md"):
        text = (bundle / name).read_text(encoding="utf-8")
        if any(marker in text for marker in PRIVATE_PATH_MARKERS):
            raise RuntimeError(f"private absolute path marker in {name}")
    total_bytes = int(np.sum(np.asarray(verified_sizes, dtype=np.int64)))
    print(f"PASS json=4 source_runs=32 raw_csv=32 raw_bytes={total_bytes} artifacts={len(manifest['artifacts'])}")


if __name__ == "__main__":
    main()
