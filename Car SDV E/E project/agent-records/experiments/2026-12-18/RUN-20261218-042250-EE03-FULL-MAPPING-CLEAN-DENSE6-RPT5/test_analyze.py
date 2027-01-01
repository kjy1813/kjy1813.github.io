#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analyze.py

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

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

    assert analysis["analysis_version"] == "ee03-clean-dense6-v1"
    assert analysis["source_revision"] == {
        "build_time_status": "clean",
        "emitted": "610c0666a868e430238d416190710a07d0cc2acf",
    }
    assert analysis["orders"] == [
        "reference-first",
        "bfs-first",
        "reference-first",
        "bfs-first",
        "reference-first",
    ]
    assert analysis["correctness"] == {
        "assignments_equivalent": 5,
        "candidate_equivalent": 5,
        "capped_match": 5,
        "comparison_complete": 5,
        "metrics_equivalent": 5,
        "objective_equivalent": 5,
        "routes_equivalent": 5,
        "search_truncated": 0,
        "validation_equivalent": 5,
    }
    assert [run["comparison_status"] for run in analysis["runs"]] == [
        "CAPPED_MATCH"
    ] * 5
    assert all(
        run["original_reference"]["assignments"]
        == run["bounded_bfs"]["assignments"]
        and run["original_reference"]["routes"]
        == run["bounded_bfs"]["routes"]
        for run in analysis["runs"]
    )
    assert analysis["timings_ns"]["mapping_wall"] == {
        "bounded_bfs": {
            "maximum": 215268,
            "median": 160068,
            "minimum": 145571,
            "samples": [160068, 215268, 146979, 208996, 145571],
        },
        "original_reference": {
            "maximum": 5603831,
            "median": 5098573,
            "minimum": 4999114,
            "samples": [5603831, 4999114, 5121165, 5031339, 5098573],
        },
        "paired_reference_minus_bfs": {
            "maximum": 5443763,
            "median": 4953002,
            "minimum": 4783846,
            "samples": [5443763, 4783846, 4974186, 4822343, 4953002],
        },
    }
    assert analysis["timings_ns"]["routing"]["original_reference"]["median"] == 4870087
    assert analysis["timings_ns"]["routing"]["bounded_bfs"]["median"] == 11072
    assert analysis["timings_ns"]["validator_evaluator"]["original_reference"]["median"] == 144131
    assert analysis["timings_ns"]["validator_evaluator"]["bounded_bfs"]["median"] == 73506
    assert analysis["materialized_completed_path_count"] == {
        "bounded_bfs": [12, 12, 12, 12, 12],
        "original_reference": [7172, 7172, 7172, 7172, 7172],
    }
    assert analysis["reference_guard"]["status"] == ["Complete"] * 5
    assert analysis["dirty_archive_comparison"]["source_revision_status"] == "dirty"
    assert analysis["dirty_archive_comparison"]["qualified_only"] is True


if __name__ == "__main__":
    main()
