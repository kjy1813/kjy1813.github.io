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
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Final, Literal, assert_never

import numpy as np
import polars as pl

Policy = Literal["fifo", "static-priority", "edf"]
PERCENTILES: Final[tuple[int, int, int]] = (50, 95, 99)
RUN_NAME: Final[re.Pattern[str]] = re.compile(
    r"SW03-REVERSE-(fifo|static-priority|edf)-W1-R([1-5])-20261218\.csv"
)
REQUIRED_COLUMNS: Final[frozenset[str]] = frozenset(
    {
        "run_id", "task_id", "sequence", "priority", "terminal_status",
        "response_ns", "actual_response_ns", "handler_wall_ns",
        "worker_thread_cpu_interval_ns", "deadline_ns", "terminal_ns",
        "observed_queue_depth_high_water", "telemetry_status",
        "enqueue_event_sequence", "dequeue_event_sequence", "enqueue_order",
    }
)


@dataclass(frozen=True, slots=True)
class SelectionRow:
    job_id: str
    task_id: str
    sequence: int
    priority: int
    deadline_ns: int
    enqueue_order: int
    enqueue_event_sequence: int
    dequeue_event_sequence: int


@dataclass(frozen=True, slots=True)
class CandidateEvidence:
    job_id: str
    enqueue_order: int
    enqueue_event_sequence: int
    priority: int
    deadline_ns: int


@dataclass(frozen=True, slots=True)
class SelectionEvidence:
    chosen_job: str
    chosen_dequeue_event_sequence: int
    fifo_job: str
    candidate_count: int
    candidates: tuple[CandidateEvidence, ...]


@dataclass(frozen=True, slots=True)
class SelectionResult:
    total_dequeues: int
    backlogged_dequeues: int
    fifo_compatible_dequeues: int
    distinguishable_non_fifo_dequeues: int
    policy_preferred_dequeues: int
    non_fifo_examples: tuple[SelectionEvidence, ...]


@dataclass(frozen=True, slots=True)
class SelectionAggregate:
    policy: Policy
    total_dequeues: int
    backlogged_dequeues: int
    fifo_compatible_dequeues: int
    distinguishable_non_fifo_dequeues: int
    policy_preferred_dequeues: int
    non_fifo_examples: tuple[SelectionEvidence, ...]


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


def preferred(candidates: tuple[SelectionRow, ...], policy: Policy) -> SelectionRow:
    match policy:
        case "fifo":
            return min(candidates, key=lambda row: row.enqueue_order)
        case "static-priority":
            return min(candidates, key=lambda row: (-row.priority, row.enqueue_order))
        case "edf":
            return min(candidates, key=lambda row: (row.deadline_ns, row.enqueue_order))
        case unreachable:
            assert_never(unreachable)


def detect_selections(rows: tuple[SelectionRow, ...], policy: Policy) -> SelectionResult:
    remaining = {row.job_id: row for row in rows}
    backlogged = 0
    fifo_compatible = 0
    policy_preferred = 0
    non_fifo: list[SelectionEvidence] = []
    for chosen in sorted(rows, key=lambda row: row.dequeue_event_sequence):
        candidates = tuple(
            row for row in remaining.values()
            if row.enqueue_event_sequence < chosen.dequeue_event_sequence
        )
        if len(candidates) >= 2:
            backlogged += 1
            fifo_choice = preferred(candidates, "fifo")
            policy_choice = preferred(candidates, policy)
            fifo_compatible += int(chosen.job_id == fifo_choice.job_id)
            policy_preferred += int(chosen.job_id == policy_choice.job_id)
            if chosen.job_id != fifo_choice.job_id:
                snapshot = tuple(
                    CandidateEvidence(
                        row.job_id, row.enqueue_order, row.enqueue_event_sequence,
                        row.priority, row.deadline_ns,
                    )
                    for row in sorted(candidates, key=lambda row: row.enqueue_order)
                )
                non_fifo.append(
                    SelectionEvidence(
                        chosen.job_id, chosen.dequeue_event_sequence, fifo_choice.job_id,
                        len(candidates), snapshot,
                    )
                )
        del remaining[chosen.job_id]
    return SelectionResult(
        len(rows), backlogged, fifo_compatible, len(non_fifo), policy_preferred,
        tuple(non_fifo[:5]),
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
            f"{run_id}:{task_id}:{sequence}", str(task_id), int(sequence), int(priority),
            int(deadline), int(order), int(enqueue_event), int(dequeue_event),
        )
        for run_id, task_id, sequence, priority, deadline, order, enqueue_event, dequeue_event
        in frame.select(
            "run_id", "task_id", "sequence", "priority", "deadline_ns", "enqueue_order",
            "enqueue_event_sequence", "dequeue_event_sequence",
        ).iter_rows()
    )


def summarize_frame(frame: pl.DataFrame) -> dict[str, int | bool | dict[str, int]]:
    counts = Counter(str(value) for value in frame.get_column("terminal_status"))
    cpu = integer_values(frame, "worker_thread_cpu_interval_ns")
    wall = integer_values(frame, "handler_wall_ns")
    return {
        "rows": frame.height,
        "terminal_counts": dict(sorted(counts.items())),
        "terminal_conservation": sum(counts.values()) == frame.height,
        "deadline_miss_count": frame.filter(pl.col("terminal_ns") > pl.col("deadline_ns")).height,
        "response_ns": distribution(integer_values(frame, "response_ns")),
        "actual_response_ns": distribution(integer_values(frame, "actual_response_ns")),
        "worker_thread_cpu_interval_ns": distribution(cpu)
        | {"sum": int(np.sum(np.asarray(cpu, dtype=np.int64)))},
        "handler_wall_ns": distribution(wall)
        | {"sum": int(np.sum(np.asarray(wall, dtype=np.int64)))},
        "queue_high_water": max(integer_values(frame, "observed_queue_depth_high_water")),
        "telemetry_complete": set(frame.get_column("telemetry_status").to_list()) == {"COMPLETE"},
    }


def run_key(path: Path) -> tuple[Policy, int]:
    match = RUN_NAME.fullmatch(path.name)
    if match is None:
        raise RuntimeError(f"unexpected filename: {path.name}")
    match match.group(1):
        case "fifo":
            policy: Policy = "fifo"
        case "static-priority":
            policy = "static-priority"
        case "edf":
            policy = "edf"
        case unexpected:
            raise RuntimeError(f"unexpected policy: {unexpected}")
    return policy, int(match.group(2))


def main() -> None:
    bundle = Path(__file__).resolve().parent
    paths = sorted((bundle / "raw").glob("SW03-REVERSE-*.csv"))
    if len(paths) != 15:
        raise RuntimeError("expected 15 reverse-order CSVs")
    frames = {path.name: read_frame(path) for path in paths}
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    conditions: list[dict[str, str | int | bool | dict[str, int]]] = []
    tasks: list[dict[str, str | int | bool | dict[str, int]]] = []
    per_run: list[dict[str, str | int | bool | dict[str, int]]] = []
    selections: list[SelectionAggregate] = []
    for policy in ("fifo", "static-priority", "edf"):
        policy_paths = sorted(
            (path for path in paths if run_key(path)[0] == policy),
            key=lambda path: run_key(path)[1],
        )
        pooled = pl.concat(tuple(frames[path.name] for path in policy_paths))
        conditions.append({"policy": policy} | summarize_frame(pooled))
        for task_id in ("logging", "perception", "control"):
            tasks.append(
                {"policy": policy, "task_id": task_id}
                | summarize_frame(pooled.filter(pl.col("task_id") == task_id))
            )
        run_results: list[SelectionResult] = []
        for path in policy_paths:
            repetition = run_key(path)[1]
            frame = frames[path.name]
            result = detect_selections(selection_rows(frame), policy)
            run_results.append(result)
            per_run.append(
                {"source_run": path.stem, "policy": policy, "repetition": repetition}
                | summarize_frame(frame)
                | {"selection": asdict(result)}
            )
        selections.append(
            SelectionAggregate(
                policy=policy,
                total_dequeues=sum(item.total_dequeues for item in run_results),
                backlogged_dequeues=sum(item.backlogged_dequeues for item in run_results),
                fifo_compatible_dequeues=sum(
                    item.fifo_compatible_dequeues for item in run_results
                ),
                distinguishable_non_fifo_dequeues=sum(
                    item.distinguishable_non_fifo_dequeues for item in run_results
                ),
                policy_preferred_dequeues=sum(
                    item.policy_preferred_dequeues for item in run_results
                ),
                non_fifo_examples=tuple(
                    example for item in run_results for example in item.non_fifo_examples
                )[:5],
            )
        )
    print(json.dumps({
        "analysis_version": "sw03-reverse-policy-v1",
        "percentile_rule": "sort ascending; index=floor((n-1)*p/100)",
        "response_definition": "response_ns = terminal_ns - scheduled release_ns",
        "selection_definition": "Per run, before each retained dequeue, candidates are not-yet-dequeued rows whose enqueue event precedes the chosen dequeue; backlog requires at least two; FIFO expects minimum enqueue_order.",
        "conditions": conditions,
        "tasks": tasks,
        "per_run": per_run,
        "selection_vs_fifo": [asdict(item) for item in selections],
        "trace_loss_count_all_15_runs": sum(
            int(run["trace"]["loss_count"]) for run in metadata["source_runs"]
        ),
    }, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
