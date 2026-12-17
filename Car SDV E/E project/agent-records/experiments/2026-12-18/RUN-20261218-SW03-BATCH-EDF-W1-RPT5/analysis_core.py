#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# Imported by analyze.py and test_analysis_core.py in this bundle.

from __future__ import annotations

import csv
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Final, TypedDict

import numpy as np

PERCENTILES: Final[tuple[int, int, int]] = (50, 95, 99)


class Distribution(TypedDict):
    p50: int
    p95: int
    p99: int
    min_observed: int
    max_observed: int
    sum: int


class MetricSummary(TypedDict):
    rows: int
    terminal_counts: dict[str, int]
    terminal_conservation: bool
    deadline_miss_count: int
    response_ns: Distribution
    actual_response_ns: Distribution
    release_lateness_ns: Distribution
    queue_wait_ns: Distribution
    start_wait_ns: Distribution
    handler_wall_ns: Distribution
    worker_wall_interval_ns: Distribution
    worker_thread_cpu_interval_ns: Distribution
    enqueue_queue_depth: Distribution
    dequeue_queue_depth: Distribution
    worker_start_queue_depth: Distribution
    terminal_queue_depth: Distribution
    observed_queue_depth_high_water: int
    missing_trace_rows: int
    telemetry_incomplete_rows: int


class GroupEvidence(TypedDict):
    release_group_count: int
    complete_release_group_count: int
    incomplete_release_group_count: int
    b_start_before_c_enqueue_count: int
    c_miss_with_b_start_before_c_enqueue_count: int


@dataclass(frozen=True, slots=True)
class AnalysisError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


@dataclass(frozen=True, slots=True)
class CsvBoundaryError(RuntimeError):
    path: Path
    field: str

    def __str__(self) -> str:
        return f"{self.path.name}: missing or empty field {self.field}"


@dataclass(frozen=True, slots=True)
class JobRow:
    run_id: str
    task_id: str
    sequence: int
    release_ns: int
    actual_release_ns: int
    enqueue_ns: int
    dequeue_ns: int
    worker_start_ns: int
    deadline_ns: int
    terminal_ns: int
    response_ns: int
    actual_response_ns: int
    release_lateness_ns: int
    handler_wall_ns: int
    worker_wall_interval_ns: int
    worker_thread_cpu_interval_ns: int
    terminal_status: str
    enqueue_event_sequence: int
    dequeue_event_sequence: int
    worker_start_event_sequence: int
    terminal_event_sequence: int
    enqueue_queue_depth: int
    dequeue_queue_depth: int
    worker_start_queue_depth: int
    terminal_queue_depth: int
    observed_queue_depth_high_water: int
    stage_status: str
    telemetry_status: str


def distribution(values: tuple[int, ...]) -> Distribution:
    if not values:
        raise AnalysisError("distribution population is empty")
    array = np.sort(np.asarray(values, dtype=np.int64))
    selected = {
        percentile: int(array[(len(array) - 1) * percentile // 100])
        for percentile in PERCENTILES
    }
    return Distribution(
        p50=selected[50], p95=selected[95], p99=selected[99],
        min_observed=int(array[0]), max_observed=int(array[-1]),
        sum=int(np.sum(array, dtype=np.int64)),
    )


def summarize(rows: tuple[JobRow, ...]) -> MetricSummary:
    terminal_counts = dict(sorted(Counter(row.terminal_status for row in rows).items()))
    return MetricSummary(
        rows=len(rows),
        terminal_counts=terminal_counts,
        terminal_conservation=sum(terminal_counts.values()) == len(rows),
        deadline_miss_count=sum(row.terminal_ns > row.deadline_ns for row in rows),
        response_ns=distribution(tuple(row.response_ns for row in rows)),
        actual_response_ns=distribution(tuple(row.actual_response_ns for row in rows)),
        release_lateness_ns=distribution(tuple(row.release_lateness_ns for row in rows)),
        queue_wait_ns=distribution(tuple(row.dequeue_ns - row.enqueue_ns for row in rows)),
        start_wait_ns=distribution(tuple(row.worker_start_ns - row.enqueue_ns for row in rows)),
        handler_wall_ns=distribution(tuple(row.handler_wall_ns for row in rows)),
        worker_wall_interval_ns=distribution(tuple(row.worker_wall_interval_ns for row in rows)),
        worker_thread_cpu_interval_ns=distribution(tuple(row.worker_thread_cpu_interval_ns for row in rows)),
        enqueue_queue_depth=distribution(tuple(row.enqueue_queue_depth for row in rows)),
        dequeue_queue_depth=distribution(tuple(row.dequeue_queue_depth for row in rows)),
        worker_start_queue_depth=distribution(tuple(row.worker_start_queue_depth for row in rows)),
        terminal_queue_depth=distribution(tuple(row.terminal_queue_depth for row in rows)),
        observed_queue_depth_high_water=max(row.observed_queue_depth_high_water for row in rows),
        missing_trace_rows=sum(row.stage_status != "COMPLETE" for row in rows),
        telemetry_incomplete_rows=sum(row.telemetry_status != "COMPLETE" for row in rows),
    )


def group_evidence(rows: tuple[JobRow, ...]) -> GroupEvidence:
    grouped: dict[int, dict[str, JobRow]] = {}
    for row in rows:
        grouped.setdefault(row.sequence, {})[row.task_id] = row
    if any(set(group) != {"A", "B", "C"} for group in grouped.values()):
        raise AnalysisError("every release group must contain exactly A, B, and C")
    complete = 0
    overlaps = 0
    overlap_misses = 0
    for group in grouped.values():
        complete += int(
            max(row.enqueue_event_sequence for row in group.values())
            < min(row.dequeue_event_sequence for row in group.values())
        )
        overlap = group["B"].worker_start_event_sequence < group["C"].enqueue_event_sequence
        overlaps += int(overlap)
        overlap_misses += int(overlap and group["C"].terminal_ns > group["C"].deadline_ns)
    count = len(grouped)
    return GroupEvidence(
        release_group_count=count,
        complete_release_group_count=complete,
        incomplete_release_group_count=count - complete,
        b_start_before_c_enqueue_count=overlaps,
        c_miss_with_b_start_before_c_enqueue_count=overlap_misses,
    )


def read_rows(path: Path) -> tuple[JobRow, ...]:
    def required(source: dict[str, str | None], field: str) -> str:
        value = source.get(field)
        if value is None or value == "":
            raise CsvBoundaryError(path, field)
        return value

    with path.open(newline="", encoding="utf-8") as stream:
        records = tuple(csv.DictReader(stream))
    fields = tuple(field.name for field in JobRow.__dataclass_fields__.values())
    return tuple(JobRow(**{
        field: required(record, field) if field in {"run_id", "task_id", "terminal_status", "stage_status", "telemetry_status"}
        else int(required(record, field))
        for field in fields
    }) for record in records)
