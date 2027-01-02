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
from dataclasses import dataclass
from pathlib import Path
from typing import Final

import numpy as np

PRIVATE_PATH_MARKERS: Final[tuple[str, ...]] = ("/tmp/", "/home/", "/workspace/")
PUBLIC_TEXT: Final[tuple[str, ...]] = (
    "config.json", "source_metadata.json", "analysis.json", "manifest.json", "summary.md",
)


@dataclass(frozen=True, slots=True)
class VerificationError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    bundle = Path(__file__).resolve().parent
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    analysis = json.loads((bundle / "analysis.json").read_text(encoding="utf-8"))
    runs = metadata["source_runs"]
    raw_files = tuple((bundle / "raw").glob("*.csv"))
    if len(runs) != 18 or metadata["run_count"] != 18 or len(raw_files) != 18:
        raise VerificationError("archive must contain exactly 18 source runs and raw CSVs")
    sizes: list[int] = []
    archived_paths: set[str] = set()
    for run in runs:
        computed = run["computed_metadata_hashes"]
        recorded = run["recorded_checksums"]
        if computed["source_config_sha256"] != recorded["config_sha256"]:
            raise VerificationError(f"source config hash mismatch: {run['run_id']}")
        if computed["source_config_sha256"] != recorded["normalized_config_sha256"]:
            raise VerificationError(f"normalized config hash mismatch: {run['run_id']}")
        if computed["source_result_sha256"] != recorded["result_sha256"]:
            raise VerificationError(f"source result hash mismatch: {run['run_id']}")
        if len(computed["source_manifest_sha256"]) != 64:
            raise VerificationError(f"invalid computed manifest hash: {run['run_id']}")
        if run["source"]["commit"] != manifest["source_commit"]:
            raise VerificationError(f"source commit mismatch: {run['run_id']}")
        if run["execution"]["status"] != "PASS" or run["execution"]["exit_code"] != 0:
            raise VerificationError(f"source execution failed: {run['run_id']}")
        trace = run["trace"]
        if trace["loss_count"] != 0 or trace["collection_status"] != "COMPLETE":
            raise VerificationError(f"source trace incomplete: {run['run_id']}")
        argv = run["invocation"]["argv_sanitized"]
        if argv[0] != "[REDACTED_EXECUTABLE]" or argv[-1] != "[REDACTED_BUNDLE_OUTPUT]":
            raise VerificationError(f"source argv path not sanitized: {run['run_id']}")
        archived_path = run["archived_result_path"]
        archived_paths.add(archived_path)
        archived = bundle / archived_path
        if digest(archived) != computed["source_result_sha256"]:
            raise VerificationError(f"archived result hash mismatch: {run['run_id']}")
        sizes.append(archived.stat().st_size)
    if archived_paths != {str(path.relative_to(bundle)) for path in raw_files}:
        raise VerificationError("raw file set differs from source metadata")
    if int(np.sum(np.asarray(sizes, dtype=np.int64))) != metadata["raw_result_total_bytes"]:
        raise VerificationError("raw byte conservation failed")
    for artifact in manifest["artifacts"]:
        if digest(bundle / artifact["path"]) != artifact["sha256"]:
            raise VerificationError(f"artifact hash mismatch: {artifact['path']}")
    if analysis["integrity"] != {
        "source_missing_trace_runs": 0, "source_runs": 18, "source_trace_loss_count": 0,
    }:
        raise VerificationError("analysis trace integrity result changed")
    for name in PUBLIC_TEXT:
        text = (bundle / name).read_text(encoding="utf-8")
        if any(marker in text for marker in PRIVATE_PATH_MARKERS):
            raise VerificationError(f"private absolute path marker in {name}")
    print(
        f"PASS source_runs=18 raw_csv=18 raw_bytes={sum(sizes)} "
        f"artifacts={len(manifest['artifacts'])} trace_loss=0"
    )


if __name__ == "__main__":
    main()
