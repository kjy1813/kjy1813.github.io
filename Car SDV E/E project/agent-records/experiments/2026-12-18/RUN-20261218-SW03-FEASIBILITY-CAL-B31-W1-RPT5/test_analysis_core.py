#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analysis_core.py

from __future__ import annotations

from analysis_core import JobRow, analyze_decisions, distribution, predict, summarize


def job(
    name: str,
    task: str,
    priority: int,
    deadline: int,
    enqueue_order: int,
    enqueue_event: int,
    dequeue_event: int,
) -> JobRow:
    return JobRow(
        name, task, 0, priority, deadline, enqueue_order, enqueue_event,
        dequeue_event, "COMPLETED_ON_TIME", deadline - 1, 10, 9, 1, 9, 8,
        "COMPLETE", "COMPLETE",
    )


def test_three_policies_use_same_actual_triple_pending_set() -> None:
    rows = (
        job("A", "A", 1, 8, 0, 0, 5),
        job("B", "B", 9, 5, 1, 1, 3),
        job("C", "C", 3, 2, 2, 2, 7),
    )
    result = analyze_decisions(rows)
    assert result.triple_pending_dequeues == 1
    assert result.three_distinct_prediction_cases == 1
    assert result.three_distinct_actual_static_priority == 1
    assert result.examples[0].predictions == {"fifo": "A", "static_priority": "B", "edf": "C"}


def test_future_enqueue_is_not_pending_at_dequeue() -> None:
    rows = (
        job("chosen", "A", 1, 8, 0, 0, 2),
        job("future", "B", 9, 1, 1, 3, 4),
    )
    result = analyze_decisions(rows)
    assert result.backlogged_dequeues == 0


def test_policy_ties_use_enqueue_order() -> None:
    rows = (
        job("old", "A", 9, 5, 0, 0, 4),
        job("new", "B", 9, 5, 1, 1, 2),
    )
    assert predict(rows, "fifo").job_id == "old"
    assert predict(rows, "static-priority").job_id == "old"
    assert predict(rows, "edf").job_id == "old"


def test_floor_percentiles_and_terminal_conservation() -> None:
    rows = (
        job("one", "A", 1, 8, 0, 0, 1),
        job("two", "B", 1, 8, 1, 2, 3),
    )
    metrics = summarize(rows)
    assert distribution((1, 2, 100))["p50"] == 2
    assert metrics["terminal_conservation"] is True
    assert metrics["deadline_miss_count"] == 0


def test_missing_trace_and_late_result_are_counted() -> None:
    row = job("late", "C", 3, 2, 0, 0, 1)
    changed = JobRow(
        row.job_id, row.task_id, row.sequence, row.priority, row.deadline_ns,
        row.enqueue_order, row.enqueue_event_sequence, row.dequeue_event_sequence,
        "LATE", 3, row.response_ns, row.actual_response_ns, row.release_lateness_ns,
        row.handler_wall_ns,
        row.worker_thread_cpu_interval_ns, "MISSING_UNEXPECTED", "COMPLETE",
    )
    metrics = summarize((changed,))
    assert metrics["deadline_miss_count"] == 1
    assert metrics["missing_trace_rows"] == 1


if __name__ == "__main__":
    test_three_policies_use_same_actual_triple_pending_set()
    test_future_enqueue_is_not_pending_at_dequeue()
    test_policy_ties_use_enqueue_order()
    test_floor_percentiles_and_terminal_conservation()
    test_missing_trace_and_late_result_are_counted()
