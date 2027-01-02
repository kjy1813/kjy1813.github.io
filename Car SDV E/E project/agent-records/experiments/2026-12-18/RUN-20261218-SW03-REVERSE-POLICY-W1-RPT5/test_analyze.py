#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5", "polars==2.2.0", "pyarrow==26.0.1"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analyze.py

from __future__ import annotations

from analyze import SelectionRow, detect_selections, percentile_floor


def test_percentile_floor_uses_documented_index_rule() -> None:
    values = (1, 2, 3, 4, 100)
    assert percentile_floor(values, 50) == 3
    assert percentile_floor(values, 95) == 4
    assert percentile_floor(values, 99) == 4


def test_selection_reconstructs_fifo_divergence_and_policy_choice() -> None:
    rows = (
        SelectionRow("logging:0", "logging", 0, 1, 30, 0, 0, 5),
        SelectionRow("control:0", "control", 0, 9, 10, 1, 1, 2),
        SelectionRow("perception:0", "perception", 0, 3, 20, 2, 3, 6),
    )
    static_result = detect_selections(rows, "static-priority")
    edf_result = detect_selections(rows, "edf")
    assert static_result.backlogged_dequeues == 2
    assert static_result.fifo_compatible_dequeues == 1
    assert static_result.distinguishable_non_fifo_dequeues == 1
    assert static_result.policy_preferred_dequeues == 1
    assert static_result.non_fifo_examples[0].chosen_job == "control:0"
    assert static_result.non_fifo_examples[0].fifo_job == "logging:0"
    assert edf_result.policy_preferred_dequeues == 1


if __name__ == "__main__":
    test_percentile_floor_uses_documented_index_rule()
    test_selection_reconstructs_fifo_divergence_and_policy_choice()
