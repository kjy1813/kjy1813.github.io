#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5", "polars==2.2.0", "pyarrow==26.0.1"]
# ///

# --- How to run ---
# From this bundle: uv run --offline analyze.py > analysis.json

from __future__ import annotations

import json
import re
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Final

import numpy as np
import polars as pl

PERCENTILES: Final[tuple[int, int, int]] = (50, 95, 99)
MIXED_NAME: Final[re.Pattern[str]] = re.compile(
    r"SW03-MIXED-(fifo|static-priority|edf)-W([12])-R([1-5])-20261218\.csv"
)
REQUIRED_COLUMNS: Final[frozenset[str]] = frozenset(
    {
        "run_id",
        "task_id",
        "terminal_status",
        "response_ns",
        "actual_response_ns",
        "handler_wall_ns",
        "worker_thread_cpu_interval_ns",
        "deadline_ns",
        "terminal_ns",
        "observed_queue_depth_high_water",
        "telemetry_status",
        "enqueue_event_sequence",
        "dequeue_event_sequence",
        "enqueue_order",
    }
)


@dataclass(frozen=True, slots=True)
class SelectionRow:
    job_id: str
    enqueue_order: int
    enqueue_event_sequence: int
    dequeue_event_sequence: int


@dataclass(frozen=True, slots=True)
class SelectionResult:
    total_dequeues: int
    backlogged_dequeues: int
    fifo_compatible_dequeues: int
    distinguishable_non_fifo_dequeues: int
    non_fifo_examples: tuple[tuple[str, str, int], ...]


def percentile_floor(values: tuple[int, ...], percentile: int) -> int:
    ordered = sorted(values)
    if not ordered:
        raise RuntimeError("percentile population is empty")
    return ordered[(len(ordered) - 1) * percentile // 100]


def distribution(values: tuple[int, ...]) -> dict[str, int]:
    return {
        f"p{percentile}": percentile_floor(values, percentile)
        for percentile in PERCENTILES
    } | {"max_observed": max(values)}


def detect_selections(rows: tuple[SelectionRow, ...]) -> SelectionResult:
    remaining = {row.job_id: row for row in rows}
    backlogged = 0
    fifo_compatible = 0
    non_fifo: list[tuple[str, str, int]] = []
    for chosen in sorted(rows, key=lambda row: row.dequeue_event_sequence):
        candidates = tuple(
            row
            for row in remaining.values()
            if row.enqueue_event_sequence < chosen.dequeue_event_sequence
        )
        if len(candidates) >= 2:
            backlogged += 1
            fifo_choice = min(candidates, key=lambda row: row.enqueue_order)
            if chosen.job_id == fifo_choice.job_id:
                fifo_compatible += 1
            else:
                non_fifo.append((chosen.job_id, fifo_choice.job_id, len(candidates)))
        del remaining[chosen.job_id]
    return SelectionResult(
        total_dequeues=len(rows),
        backlogged_dequeues=backlogged,
        fifo_compatible_dequeues=fifo_compatible,
        distinguishable_non_fifo_dequeues=len(non_fifo),
        non_fifo_examples=tuple(non_fifo[:10]),
    )


def read_frame(path: Path) -> pl.DataFrame:
    frame = pl.read_csv(path)
    missing = REQUIRED_COLUMNS.difference(frame.columns)
    if missing:
        raise RuntimeError(f"{path.name} missing columns: {sorted(missing)}")
    return frame


def integer_values(frame: pl.DataFrame, column: str) -> tuple[int, ...]:
    return tuple(int(value) for value in frame.get_column(column).to_list())


def selection_rows(frame: pl.DataFrame) -> tuple[SelectionRow, ...]:
    return tuple(
        SelectionRow(
            job_id=f"{run_id}:{task_id}:{sequence}",
            enqueue_order=int(enqueue_order),
            enqueue_event_sequence=int(enqueue_event),
            dequeue_event_sequence=int(dequeue_event),
        )
        for run_id, task_id, sequence, enqueue_order, enqueue_event, dequeue_event in frame.select(
            "run_id",
            "task_id",
            "sequence",
            "enqueue_order",
            "enqueue_event_sequence",
            "dequeue_event_sequence",
        ).iter_rows()
    )


def summarize_frame(frame: pl.DataFrame) -> dict[str, int | bool | dict[str, int]]:
    terminal_counts = Counter(str(value) for value in frame.get_column("terminal_status"))
    rows = frame.height
    deadline_misses = frame.filter(pl.col("terminal_ns") > pl.col("deadline_ns")).height
    cpu_values = integer_values(frame, "worker_thread_cpu_interval_ns")
    wall_values = integer_values(frame, "handler_wall_ns")
    return {
        "rows": rows,
        "terminal_counts": dict(sorted(terminal_counts.items())),
        "terminal_conservation": sum(terminal_counts.values()) == rows,
        "deadline_miss_count": deadline_misses,
        "response_ns": distribution(integer_values(frame, "response_ns")),
        "actual_response_ns": distribution(integer_values(frame, "actual_response_ns")),
        "worker_thread_cpu_interval_ns": distribution(cpu_values)
        | {"sum": int(np.sum(np.asarray(cpu_values, dtype=np.int64)))},
        "handler_wall_ns": distribution(wall_values)
        | {"sum": int(np.sum(np.asarray(wall_values, dtype=np.int64)))},
        "queue_high_water": max(integer_values(frame, "observed_queue_depth_high_water")),
        "telemetry_complete": set(frame.get_column("telemetry_status").to_list()) == {"COMPLETE"},
    }


def condition_key(path: Path) -> tuple[str, int, int]:
    match = MIXED_NAME.fullmatch(path.name)
    if match is None:
        raise RuntimeError(f"unexpected mixed filename: {path.name}")
    return match.group(1), int(match.group(2)), int(match.group(3))


def main() -> None:
    bundle = Path(__file__).resolve().parent
    raw = bundle / "raw"
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    mixed_paths = sorted(path for path in raw.glob("SW03-MIXED-*.csv"))
    calibration_paths = sorted(path for path in raw.glob("SW03-CAL-*.csv"))
    if len(mixed_paths) != 30 or len(calibration_paths) != 2:
        raise RuntimeError("expected 30 mixed and 2 calibration CSVs")

    frames = {path.name: read_frame(path) for path in mixed_paths}
    per_run: list[dict[str, str | int | bool | dict[str, int]]] = []
    conditions: list[dict[str, str | int | bool | dict[str, int]]] = []
    selections: list[dict[str, str | int | tuple[tuple[str, str, int], ...]]] = []
    one_ms_tasks: list[dict[str, str | int | bool | dict[str, int]]] = []
    for policy in ("fifo", "static-priority", "edf"):
        for workers in (1, 2):
            paths = sorted(
                (path for path in mixed_paths if condition_key(path)[:2] == (policy, workers)),
                key=lambda path: condition_key(path)[2],
            )
            pooled = pl.concat(tuple(frames[path.name] for path in paths))
            conditions.append({"policy": policy, "workers": workers} | summarize_frame(pooled))
            control = pooled.filter(pl.col("task_id") == "control")
            one_ms_tasks.append({"policy": policy, "workers": workers} | summarize_frame(control))
            run_selections = tuple(
                detect_selections(selection_rows(frames[path.name])) for path in paths
            )
            selections.append(
                {
                    "policy": policy,
                    "workers": workers,
                    "total_dequeues": sum(result.total_dequeues for result in run_selections),
                    "backlogged_dequeues": sum(result.backlogged_dequeues for result in run_selections),
                    "fifo_compatible_dequeues": sum(
                        result.fifo_compatible_dequeues for result in run_selections
                    ),
                    "distinguishable_non_fifo_dequeues": sum(
                        result.distinguishable_non_fifo_dequeues for result in run_selections
                    ),
                    "non_fifo_examples": tuple(
                        example
                        for result in run_selections
                        for example in result.non_fifo_examples
                    )[:10],
                }
            )
            for path in paths:
                _, _, repetition = condition_key(path)
                per_run.append(
                    {"source_run": path.stem, "policy": policy, "workers": workers, "repetition": repetition}
                    | summarize_frame(frames[path.name])
                )

    calibration = [
        {"source_run": path.stem} | summarize_frame(read_frame(path)) for path in calibration_paths
    ]
    source_runs = metadata["source_runs"]
    trace_loss_count = sum(int(run["trace"]["loss_count"]) for run in source_runs)
    print(
        json.dumps(
            {
                "analysis_version": "sw03-mixed-policy-v1",
                "percentile_rule": "sort ascending; index=floor((n-1)*p/100)",
                "response_definition": "response_ns = terminal_ns - scheduled release_ns",
                "selection_definition": "At each retained dequeue event, reconstruct all not-yet-dequeued rows whose enqueue event precedes it; backlog means at least two candidates; FIFO expects minimum enqueue_order.",
                "conditions": conditions,
                "one_ms_control_task": one_ms_tasks,
                "per_run": per_run,
                "selection_vs_fifo": selections,
                "calibration": calibration,
                "trace_loss_count_all_32_runs": trace_loss_count,
            },
            indent=2,
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    main()
