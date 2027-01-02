#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5", "polars==2.2.0", "pyarrow==26.0.1"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analyze.py

from __future__ import annotations

from analyze import SelectionRow, analyze_decisions, predict


def test_three_policies_predict_three_distinct_jobs_on_same_candidates() -> None:
    rows = (
        SelectionRow("A:0", "A", 0, 1, 8, 0, 0, 5),
        SelectionRow("B:0", "B", 0, 9, 5, 1, 1, 3),
        SelectionRow("C:0", "C", 0, 3, 2, 2, 2, 7),
    )
    result = analyze_decisions(rows)
    assert result.three_distinct_prediction_cases == 1
    assert result.three_distinct_observed_static_priority == 1
    assert result.actual_non_fifo_dequeues == 1
    example = result.three_distinct_examples[0]
    assert (example.fifo_job, example.static_priority_job, example.edf_job) == (
        "A:0", "B:0", "C:0",
    )


def test_priority_and_deadline_ties_use_fifo_enqueue_order() -> None:
    rows = (
        SelectionRow("old", "A", 0, 9, 5, 0, 0, 4),
        SelectionRow("new", "B", 0, 9, 5, 1, 1, 2),
    )
    assert predict(rows, "fifo").job_id == "old"
    assert predict(rows, "static-priority").job_id == "old"
    assert predict(rows, "edf").job_id == "old"


if __name__ == "__main__":
    test_three_policies_predict_three_distinct_jobs_on_same_candidates()
    test_priority_and_deadline_ties_use_fifo_enqueue_order()
