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
    assert analysis["analysis_version"] == "ee03-agx-routing-placement-v1"
    routing = analysis["routing"]
    assert routing["source_file_count"] == 30
    assert routing["correctness"] == {
        "comparison_complete_count": 30,
        "full_search_count": 30,
        "routes_equivalent_count": 30,
        "search_truncated_count": 0,
    }
    assert len(routing["conditions"]) == 6
    dense_six = next(
        condition
        for condition in routing["conditions"]
        if condition["fixture"] == "dense" and condition["middle_nodes"] == 6
    )
    assert dense_six["seeds"] == [1, 2, 3, 4, 5]
    assert dense_six["orders"] == [
        "reference-first", "bfs-first", "reference-first", "bfs-first", "reference-first"
    ]
    assert dense_six["materialized_completed_path_count"]["reference"] == [1956] * 5
    assert dense_six["materialized_completed_path_count"]["bounded_bfs"] == [1] * 5

    placement = analysis["placement"]
    assert placement["source_file_count"] == 5
    assert placement["result_condition_count"] == 12
    assert placement["modeled_outputs_invariant_across_repetitions"] is True
    assert placement["all_results_feasible"] is True
    assert placement["all_exhaustive_searches_complete"] is True
    assert len(placement["conditions"]) == 12
    assert placement["topology_resources_equal"] is True
    assert analysis["claim_limits"]["confidence_claim"] == "none; five samples per condition"


if __name__ == "__main__":
    main()
