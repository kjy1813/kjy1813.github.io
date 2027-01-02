#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_analysis_core.py

from __future__ import annotations

from dataclasses import replace

from analysis_core import JobRow, distribution, group_evidence, summarize


def job(task: str, enqueue: int, dequeue: int, start: int, terminal: int = 9) -> JobRow:
    return JobRow(
        run_id="run", task_id=task, sequence=0, release_ns=0, actual_release_ns=1,
        enqueue_ns=2, dequeue_ns=3, worker_start_ns=4, deadline_ns=10,
        terminal_ns=terminal, response_ns=terminal, actual_response_ns=terminal - 1,
        release_lateness_ns=1, handler_wall_ns=1, worker_wall_interval_ns=1,
        worker_thread_cpu_interval_ns=1,
        terminal_status="COMPLETED_ON_TIME" if terminal <= 10 else "LATE",
        enqueue_event_sequence=enqueue, dequeue_event_sequence=dequeue,
        worker_start_event_sequence=start, terminal_event_sequence=start + 1,
        enqueue_queue_depth=1, dequeue_queue_depth=0, worker_start_queue_depth=0,
        terminal_queue_depth=0, observed_queue_depth_high_water=3,
        stage_status="COMPLETE", telemetry_status="COMPLETE",
    )


def test_complete_group_and_overlap_use_event_sequence() -> None:
    rows = (job("A", 0, 4, 5), job("B", 1, 6, 7), job("C", 2, 8, 9))
    evidence = group_evidence(rows)
    assert evidence["complete_release_group_count"] == 1
    assert evidence["b_start_before_c_enqueue_count"] == 0


def test_overlap_miss_is_subset_of_overlap() -> None:
    rows = (
        job("A", 0, 2, 3),
        job("B", 1, 4, 5),
        replace(job("C", 6, 7, 8), terminal_ns=11, terminal_status="LATE"),
    )
    evidence = group_evidence(rows)
    assert evidence["complete_release_group_count"] == 0
    assert evidence["b_start_before_c_enqueue_count"] == 1
    assert evidence["c_miss_with_b_start_before_c_enqueue_count"] == 1


def test_floor_percentiles_and_terminal_conservation() -> None:
    rows = (job("A", 0, 2, 3), job("B", 1, 4, 5))
    assert distribution((1, 2, 100))["p50"] == 2
    assert summarize(rows)["terminal_conservation"] is True


if __name__ == "__main__":
    test_complete_group_and_overlap_use_event_sequence()
    test_overlap_miss_is_subset_of_overlap()
    test_floor_percentiles_and_terminal_conservation()
