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

PRIVATE_PATH_MARKERS: Final[tuple[str, ...]] = tuple(
    "/" + directory + "/" for directory in ("tmp", "home", "workspace")
)
PUBLIC_TEXT: Final[tuple[str, ...]] = (
    "analysis.json", "analysis_core.py", "analyze.py", "config.json", "manifest.json",
    "source_metadata.json", "summary.md", "test_analysis_core.py", "test_archive.py",
    "verify_archive.py",
)
SOURCE_COMMIT: Final = "9b7392fe85c2b8541ed548e34823baaf55dbcfef"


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
    if len(runs) != 10 or metadata["run_count"] != 10 or len(raw_files) != 10:
        raise VerificationError("archive must contain exactly ten source runs and raw CSVs")
    sizes: list[int] = []
    archived_paths: set[str] = set()
    for expected_order, run in enumerate(runs, 1):
        computed = run["computed_source_hashes"]
        recorded = run["recorded_checksums"]
        if run["execution_order"] != expected_order:
            raise VerificationError(f"execution order is not contiguous: {run['run_id']}")
        if computed["config_sha256"] != recorded["config_sha256"]:
            raise VerificationError(f"source config hash mismatch: {run['run_id']}")
        if computed["config_sha256"] != recorded["normalized_config_sha256"]:
            raise VerificationError(f"normalized config hash mismatch: {run['run_id']}")
        if computed["result_sha256"] != recorded["result_sha256"]:
            raise VerificationError(f"source result hash mismatch: {run['run_id']}")
        if len(computed["manifest_sha256"]) != 64:
            raise VerificationError(f"invalid computed manifest hash: {run['run_id']}")
        if run["source"]["commit"] != SOURCE_COMMIT or run["source"]["dirty"] is not False:
            raise VerificationError(f"source provenance mismatch: {run['run_id']}")
        if run["execution"] != {
            "end_time_utc": run["execution"]["end_time_utc"],
            "exit_code": 0,
            "start_time_utc": run["execution"]["start_time_utc"],
            "status": "PASS",
        }:
            raise VerificationError(f"source execution failed: {run['run_id']}")
        trace = run["trace"]
        if trace["event_count"] != 360 or trace["loss_count"] != 0 or trace["collection_status"] != "COMPLETE" or trace["telemetry_status"] != "COMPLETE":
            raise VerificationError(f"source trace incomplete: {run['run_id']}")
        argv = run["invocation"]["argv_sanitized"]
        if argv[0] != "[REDACTED_EXECUTABLE]" or argv[-1] != "[REDACTED_BUNDLE_OUTPUT]":
            raise VerificationError(f"source argv path not sanitized: {run['run_id']}")
        archived_path = run["archived_result_path"]
        archived_paths.add(archived_path)
        archived = bundle / archived_path
        if digest(archived) != computed["result_sha256"]:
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
        "missing_trace_rows": 0,
        "rows": 900,
        "source_runs": 10,
        "telemetry_incomplete_rows": 0,
        "trace_event_count": 3600,
        "trace_loss_count": 0,
    }:
        raise VerificationError("analysis integrity result changed")
    if any(not row["terminal_conservation"] for row in analysis["by_run"]):
        raise VerificationError("terminal conservation failed")
    for name in PUBLIC_TEXT:
        text = (bundle / name).read_text(encoding="utf-8")
        if any(marker in text for marker in PRIVATE_PATH_MARKERS):
            raise VerificationError(f"private absolute path marker in {name}")
    print(
        f"PASS source_runs=10 raw_csv=10 raw_bytes={sum(sizes)} rows=900 "
        f"artifacts={len(manifest['artifacts'])} trace_events=3600 trace_loss=0"
    )


if __name__ == "__main__":
    main()
