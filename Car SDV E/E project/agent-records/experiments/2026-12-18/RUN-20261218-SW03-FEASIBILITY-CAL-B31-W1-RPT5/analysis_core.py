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
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Final, Literal, TypedDict, assert_never

import numpy as np

Policy = Literal["fifo", "static-priority", "edf"]
PERCENTILES: Final[tuple[int, int, int]] = (50, 95, 99)


class Distribution(TypedDict):
    p50: int
    p95: int
    p99: int
    min_observed: int
    max_observed: int
    sum: int


class Predictions(TypedDict):
    fifo: str
    static_priority: str
    edf: str


class MetricSummary(TypedDict):
    rows: int
    terminal_counts: dict[str, int]
    terminal_conservation: bool
    deadline_miss_count: int
    response_ns: Distribution
    actual_response_ns: Distribution
    release_lateness_ns: Distribution
    handler_wall_ns: Distribution
    worker_thread_cpu_interval_ns: Distribution
    missing_trace_rows: int
    telemetry_incomplete_rows: int


@dataclass(frozen=True, slots=True)
class AnalysisError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


@dataclass(frozen=True, slots=True)
class JobRow:
    job_id: str
    task_id: str
    sequence: int
    priority: int
    deadline_ns: int
    enqueue_order: int
    enqueue_event_sequence: int
    dequeue_event_sequence: int
    terminal_status: str
    terminal_ns: int
    response_ns: int
    actual_response_ns: int
    release_lateness_ns: int
    handler_wall_ns: int
    worker_thread_cpu_interval_ns: int
    stage_status: str
    telemetry_status: str


@dataclass(frozen=True, slots=True)
class DecisionExample:
    chosen_job: str
    dequeue_event_sequence: int
    candidate_jobs: tuple[str, ...]
    predictions: Predictions


@dataclass(frozen=True, slots=True)
class DecisionStats:
    total_dequeues: int
    backlogged_dequeues: int
    two_candidate_dequeues: int
    three_or_more_candidate_dequeues: int
    triple_pending_dequeues: int
    actual_matches_fifo: int
    actual_matches_static_priority: int
    actual_matches_edf: int
    three_distinct_prediction_cases: int
    three_distinct_actual_fifo: int
    three_distinct_actual_static_priority: int
    three_distinct_actual_edf: int
    three_distinct_actual_other: int
    examples: tuple[DecisionExample, ...]


@dataclass(frozen=True, slots=True)
class CsvBoundaryError(RuntimeError):
    path: Path
    field: str

    def __str__(self) -> str:
        return f"{self.path.name}: missing or empty field {self.field}"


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


def predict(candidates: tuple[JobRow, ...], policy: Policy) -> JobRow:
    match policy:
        case "fifo":
            return min(candidates, key=lambda row: row.enqueue_order)
        case "static-priority":
            return min(candidates, key=lambda row: (-row.priority, row.enqueue_order))
        case "edf":
            return min(candidates, key=lambda row: (row.deadline_ns, row.enqueue_order))
        case unreachable:
            assert_never(unreachable)


def analyze_decisions(rows: tuple[JobRow, ...]) -> DecisionStats:
    counters: Counter[str] = Counter()
    examples: list[DecisionExample] = []
    remaining = {row.job_id: row for row in rows}
    for chosen in sorted(rows, key=lambda row: row.dequeue_event_sequence):
        candidates = tuple(
            row for row in remaining.values()
            if row.enqueue_event_sequence < chosen.dequeue_event_sequence
        )
        if len(candidates) >= 2:
            counters["backlogged"] += 1
            counters["two"] += int(len(candidates) == 2)
            counters["three_plus"] += int(len(candidates) >= 3)
            fifo = predict(candidates, "fifo")
            static = predict(candidates, "static-priority")
            edf = predict(candidates, "edf")
            counters["match_fifo"] += int(chosen.job_id == fifo.job_id)
            counters["match_static"] += int(chosen.job_id == static.job_id)
            counters["match_edf"] += int(chosen.job_id == edf.job_id)
            triple = {row.task_id for row in candidates}.issuperset({"A", "B", "C"})
            counters["triple_pending"] += int(triple)
            if len({fifo.job_id, static.job_id, edf.job_id}) == 3:
                counters["distinct"] += 1
                labels = {
                    fifo.job_id: "distinct_fifo", static.job_id: "distinct_static",
                    edf.job_id: "distinct_edf",
                }
                counters[labels.get(chosen.job_id, "distinct_other")] += 1
                if len(examples) < 5:
                    examples.append(DecisionExample(
                        chosen.job_id, chosen.dequeue_event_sequence,
                        tuple(row.job_id for row in sorted(candidates, key=lambda row: row.enqueue_order)),
                        Predictions(fifo=fifo.job_id, static_priority=static.job_id, edf=edf.job_id),
                    ))
        del remaining[chosen.job_id]
    return DecisionStats(
        len(rows), counters["backlogged"], counters["two"], counters["three_plus"],
        counters["triple_pending"], counters["match_fifo"], counters["match_static"],
        counters["match_edf"], counters["distinct"], counters["distinct_fifo"],
        counters["distinct_static"], counters["distinct_edf"],
        counters["distinct_other"], tuple(examples),
    )


def summarize(rows: tuple[JobRow, ...]) -> MetricSummary:
    terminal_counts = dict(sorted(Counter(row.terminal_status for row in rows).items()))
    return MetricSummary(
        rows=len(rows), terminal_counts=terminal_counts,
        terminal_conservation=sum(terminal_counts.values()) == len(rows),
        deadline_miss_count=sum(row.terminal_ns > row.deadline_ns for row in rows),
        response_ns=distribution(tuple(row.response_ns for row in rows)),
        actual_response_ns=distribution(tuple(row.actual_response_ns for row in rows)),
        release_lateness_ns=distribution(tuple(row.release_lateness_ns for row in rows)),
        handler_wall_ns=distribution(tuple(row.handler_wall_ns for row in rows)),
        worker_thread_cpu_interval_ns=distribution(
            tuple(row.worker_thread_cpu_interval_ns for row in rows)
        ),
        missing_trace_rows=sum(row.stage_status != "COMPLETE" for row in rows),
        telemetry_incomplete_rows=sum(row.telemetry_status != "COMPLETE" for row in rows),
    )


def read_rows(path: Path) -> tuple[JobRow, ...]:
    def required(source: dict[str, str | None], field: str) -> str:
        value = source.get(field)
        if value is None or value == "":
            raise CsvBoundaryError(path, field)
        return value

    with path.open(newline="", encoding="utf-8") as stream:
        records = tuple(csv.DictReader(stream))
    return tuple(
        JobRow(
            f"{required(record, 'run_id')}:{required(record, 'task_id')}:{required(record, 'sequence')}",
            required(record, "task_id"), int(required(record, "sequence")),
            int(required(record, "priority")), int(required(record, "deadline_ns")),
            int(required(record, "enqueue_order")),
            int(required(record, "enqueue_event_sequence")),
            int(required(record, "dequeue_event_sequence")),
            required(record, "terminal_status"), int(required(record, "terminal_ns")),
            int(required(record, "response_ns")), int(required(record, "actual_response_ns")),
            int(required(record, "release_lateness_ns")),
            int(required(record, "handler_wall_ns")),
            int(required(record, "worker_thread_cpu_interval_ns")),
            required(record, "stage_status"), required(record, "telemetry_status"),
        )
        for record in records
    )


def decision_dict(result: DecisionStats) -> dict[str, int | list[dict[str, str | int | list[str] | Predictions]]]:
    values = asdict(result)
    values["examples"] = [asdict(example) for example in result.examples]
    return values
