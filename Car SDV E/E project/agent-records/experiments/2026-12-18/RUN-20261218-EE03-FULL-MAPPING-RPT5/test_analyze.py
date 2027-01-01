#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analyze.py

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

import numpy as np


def main() -> None:
    bundle = Path(__file__).resolve().parent
    completed = subprocess.run(
        [sys.executable, str(bundle / "analyze.py")],
        cwd=bundle,
        check=True,
        capture_output=True,
        text=True,
    )
    analysis = json.loads(completed.stdout)

    assert np.__version__ == "2.5.5"
    assert analysis["analysis_version"] == "ee03-agx-full-mapping-v1"
    assert analysis["source_file_counts"] == {
        "failed_attempts": 1,
        "successful_comparisons": 30,
    }
    assert analysis["source_revision"] == {
        "emitted": "4b3e5791a8c47aecce6ba08aad0791f72b7d4a11-dirty",
        "status": "dirty",
    }
    assert analysis["correctness"] == {
        "assignments_equivalent": 30,
        "candidate_equivalent": 30,
        "capped_match": 30,
        "comparison_complete": 30,
        "feasibility_equivalent": 30,
        "mapping_equivalent": 30,
        "metrics_equivalent": 30,
        "objective_equivalent": 30,
        "routes_equivalent": 30,
        "search_truncated": 0,
        "validation_equivalent": 30,
    }
    assert len(analysis["conditions"]) == 6
    dense_six = next(
        condition
        for condition in analysis["conditions"]
        if condition["fixture"] == "dense" and condition["middle_nodes"] == 6
    )
    assert dense_six["comparison_status"] == ["CAPPED_MATCH"] * 5
    assert dense_six["orders"] == [
        "reference-first",
        "bfs-first",
        "reference-first",
        "bfs-first",
        "reference-first",
    ]
    assert dense_six["timings_ns"]["mapping_wall"]["original_reference"][
        "samples"
    ] == [5118978, 5019617, 5057026, 5014497, 5094273]
    assert dense_six["timings_ns"]["mapping_wall"]["bounded_bfs"][
        "samples"
    ] == [146530, 197987, 147234, 203619, 144610]
    assert dense_six["timings_ns"]["routing"]["paired_reference_minus_bfs"][
        "samples"
    ] == [4863487, 4809117, 4804063, 4806973, 4885407]
    assert dense_six["timings_ns"]["validator_evaluator"][
        "paired_reference_minus_bfs"
    ]["median"] == 39809
    assert dense_six["materialized_completed_path_count"] == {
        "bounded_bfs": [12, 12, 12, 12, 12],
        "original_reference": [7172, 7172, 7172, 7172, 7172],
    }
    assert dense_six["reference_guard"]["status"] == ["Complete"] * 5
    assert analysis["failed_attempt"] == {
        "archived_stdout_bytes": 0,
        "exit_code": 2,
        "fixture": "sparse",
        "middle_nodes": 2,
        "reason": "CLI accepts middle_nodes only in the inclusive range [4,8]",
        "repetition": 1,
        "stderr_archived": False,
    }


if __name__ == "__main__":
    main()
