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


def test_selection_detects_fifo_and_distinguishable_non_fifo() -> None:
    rows = (
        SelectionRow("old", 0, 0, 5),
        SelectionRow("later", 1, 1, 2),
        SelectionRow("last", 2, 2, 6),
    )
    result = detect_selections(rows)
    assert result.backlogged_dequeues == 2
    assert result.fifo_compatible_dequeues == 1
    assert result.distinguishable_non_fifo_dequeues == 1
    assert result.non_fifo_examples == (("later", "old", 2),)


if __name__ == "__main__":
    test_percentile_floor_uses_documented_index_rule()
    test_selection_detects_fifo_and_distinguishable_non_fifo()
