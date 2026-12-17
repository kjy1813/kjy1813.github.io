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
    r"SW03-CONFLICT-(fifo|static-priority|edf)-W1-R([1-5])-20261218\.csv"
)
REQUIRED_COLUMNS: Final[frozenset[str]] = frozenset({
    "run_id", "task_id", "sequence", "priority", "terminal_status", "response_ns",
    "actual_response_ns", "handler_wall_ns", "worker_thread_cpu_interval_ns",
    "deadline_ns", "terminal_ns", "observed_queue_depth_high_water", "telemetry_status",
    "enqueue_event_sequence", "dequeue_event_sequence", "enqueue_order",
})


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
class DecisionEvidence:
    chosen_job: str
    dequeue_event_sequence: int
    fifo_job: str
    static_priority_job: str
    edf_job: str
    candidates: tuple[CandidateEvidence, ...]


@dataclass(frozen=True, slots=True)
class DecisionResult:
    total_dequeues: int
    backlogged_dequeues: int
    two_candidate_dequeues: int
    three_or_more_candidate_dequeues: int
    actual_non_fifo_dequeues: int
    actual_matches_fifo: int
    actual_matches_static_priority: int
    actual_matches_edf: int
    three_distinct_prediction_cases: int
    three_distinct_observed_fifo: int
    three_distinct_observed_static_priority: int
    three_distinct_observed_edf: int
    three_distinct_observed_other: int
    three_distinct_examples: tuple[DecisionEvidence, ...]


def percentile_floor(values: tuple[int, ...], percentile: int) -> int:
    ordered = sorted(values)
    if not ordered:
        raise RuntimeError("percentile population is empty")
    return ordered[(len(ordered) - 1) * percentile // 100]


def distribution(values: tuple[int, ...]) -> dict[str, int]:
    return {f"p{p}": percentile_floor(values, p) for p in PERCENTILES} | {
        "max_observed": max(values)
    }


def predict(candidates: tuple[SelectionRow, ...], policy: Policy) -> SelectionRow:
    match policy:
        case "fifo":
            return min(candidates, key=lambda row: row.enqueue_order)
        case "static-priority":
            return min(candidates, key=lambda row: (-row.priority, row.enqueue_order))
        case "edf":
            return min(candidates, key=lambda row: (row.deadline_ns, row.enqueue_order))
        case unreachable:
            assert_never(unreachable)


def analyze_decisions(rows: tuple[SelectionRow, ...]) -> DecisionResult:
    remaining = {row.job_id: row for row in rows}
    backlog = two = three_plus = non_fifo = matches_fifo = matches_static = matches_edf = 0
    distinct = observed_fifo = observed_static = observed_edf = observed_other = 0
    examples: list[DecisionEvidence] = []
    for chosen in sorted(rows, key=lambda row: row.dequeue_event_sequence):
        candidates = tuple(
            row for row in remaining.values()
            if row.enqueue_event_sequence < chosen.dequeue_event_sequence
        )
        if len(candidates) >= 2:
            backlog += 1
            two += int(len(candidates) == 2)
            three_plus += int(len(candidates) >= 3)
            fifo = predict(candidates, "fifo")
            static = predict(candidates, "static-priority")
            edf = predict(candidates, "edf")
            non_fifo += int(chosen.job_id != fifo.job_id)
            matches_fifo += int(chosen.job_id == fifo.job_id)
            matches_static += int(chosen.job_id == static.job_id)
            matches_edf += int(chosen.job_id == edf.job_id)
            if len({fifo.job_id, static.job_id, edf.job_id}) == 3:
                distinct += 1
                observed_fifo += int(chosen.job_id == fifo.job_id)
                observed_static += int(chosen.job_id == static.job_id)
                observed_edf += int(chosen.job_id == edf.job_id)
                observed_other += int(chosen.job_id not in {fifo.job_id, static.job_id, edf.job_id})
                if len(examples) < 5:
                    snapshot = tuple(
                        CandidateEvidence(
                            row.job_id, row.enqueue_order, row.enqueue_event_sequence,
                            row.priority, row.deadline_ns,
                        )
                        for row in sorted(candidates, key=lambda row: row.enqueue_order)
                    )
                    examples.append(DecisionEvidence(
                        chosen.job_id, chosen.dequeue_event_sequence, fifo.job_id,
                        static.job_id, edf.job_id, snapshot,
                    ))
        del remaining[chosen.job_id]
    return DecisionResult(
        len(rows), backlog, two, three_plus, non_fifo, matches_fifo, matches_static,
        matches_edf, distinct, observed_fifo, observed_static, observed_edf,
        observed_other, tuple(examples),
    )


def read_frame(path: Path) -> pl.DataFrame:
    frame = pl.read_csv(path)
    missing = REQUIRED_COLUMNS.difference(frame.columns)
    if missing:
        raise RuntimeError(f"{path.name} missing columns: {sorted(missing)}")
    return frame


def values(frame: pl.DataFrame, column: str) -> tuple[int, ...]:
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


def summarize(frame: pl.DataFrame) -> dict[str, int | bool | dict[str, int]]:
    counts = Counter(str(value) for value in frame.get_column("terminal_status"))
    cpu = values(frame, "worker_thread_cpu_interval_ns")
    wall = values(frame, "handler_wall_ns")
    return {
        "rows": frame.height,
        "terminal_counts": dict(sorted(counts.items())),
        "terminal_conservation": sum(counts.values()) == frame.height,
        "deadline_miss_count": frame.filter(pl.col("terminal_ns") > pl.col("deadline_ns")).height,
        "response_ns": distribution(values(frame, "response_ns")),
        "actual_response_ns": distribution(values(frame, "actual_response_ns")),
        "worker_thread_cpu_interval_ns": distribution(cpu)
        | {"sum": int(np.sum(np.asarray(cpu, dtype=np.int64)))},
        "handler_wall_ns": distribution(wall)
        | {"sum": int(np.sum(np.asarray(wall, dtype=np.int64)))},
        "queue_high_water": max(values(frame, "observed_queue_depth_high_water")),
        "telemetry_complete": set(frame.get_column("telemetry_status").to_list()) == {"COMPLETE"},
    }


def run_key(path: Path) -> tuple[Policy, int]:
    match = RUN_NAME.fullmatch(path.name)
    if match is None:
        raise RuntimeError(f"unexpected filename: {path.name}")
    match match.group(1):
        case "fifo": policy: Policy = "fifo"
        case "static-priority": policy = "static-priority"
        case "edf": policy = "edf"
        case unexpected: raise RuntimeError(f"unexpected policy: {unexpected}")
    return policy, int(match.group(2))


def main() -> None:
    bundle = Path(__file__).resolve().parent
    paths = sorted((bundle / "raw").glob("SW03-CONFLICT-*.csv"))
    if len(paths) != 15:
        raise RuntimeError("expected 15 conflict CSVs")
    frames = {path.name: read_frame(path) for path in paths}
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    conditions = []
    tasks = []
    per_run = []
    decisions = []
    for policy in ("fifo", "static-priority", "edf"):
        policy_paths = sorted(
            (path for path in paths if run_key(path)[0] == policy),
            key=lambda path: run_key(path)[1],
        )
        pooled = pl.concat(tuple(frames[path.name] for path in policy_paths))
        conditions.append({"policy": policy} | summarize(pooled))
        for task_id in ("A", "B", "C"):
            tasks.append({"policy": policy, "task_id": task_id} | summarize(
                pooled.filter(pl.col("task_id") == task_id)
            ))
        run_results = []
        for path in policy_paths:
            frame = frames[path.name]
            result = analyze_decisions(selection_rows(frame))
            run_results.append(result)
            per_run.append(
                {"source_run": path.stem, "policy": policy, "repetition": run_key(path)[1]}
                | summarize(frame) | {"decision_comparison": asdict(result)}
            )
        decisions.append({
            "policy": policy,
            **{
                field: sum(int(getattr(result, field)) for result in run_results)
                for field in DecisionResult.__dataclass_fields__
                if field != "three_distinct_examples"
            },
            "three_distinct_examples": [
                asdict(example) for result in run_results
                for example in result.three_distinct_examples
            ][:5],
        })
    print(json.dumps({
        "analysis_version": "sw03-conflict-policy-v1",
        "percentile_rule": "sort ascending; index=floor((n-1)*p/100)",
        "selection_definition": "Per run, candidates are not-yet-dequeued rows whose enqueue event precedes the actual dequeue. All three policies predict on that identical set; priority/deadline ties use minimum enqueue_order.",
        "conditions": conditions, "tasks": tasks, "per_run": per_run,
        "decision_comparison": decisions,
        "trace_loss_count_all_15_runs": sum(
            int(run["trace"]["loss_count"]) for run in metadata["source_runs"]
        ),
    }, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
