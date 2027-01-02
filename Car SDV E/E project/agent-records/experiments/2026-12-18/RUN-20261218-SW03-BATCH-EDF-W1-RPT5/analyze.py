#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline analyze.py > analysis.json

from __future__ import annotations

import json
import re
from pathlib import Path
from typing import Final, Literal

from analysis_core import AnalysisError, JobRow, group_evidence, read_rows, summarize

AdmissionMode = Literal["per-job", "same-release-batch"]
MODES: Final[tuple[AdmissionMode, AdmissionMode]] = ("per-job", "same-release-batch")
TASKS: Final[tuple[str, str, str]] = ("A", "B", "C")
NAME: Final[re.Pattern[str]] = re.compile(
    r"SW03-BATCH-(per-job|same-release-batch)-R([1-5])-20261218\.csv"
)


def path_key(path: Path) -> tuple[AdmissionMode, int]:
    match = NAME.fullmatch(path.name)
    if match is None:
        raise AnalysisError(f"unexpected raw filename: {path.name}")
    mode_text = match.group(1)
    mode: AdmissionMode = "per-job" if mode_text == "per-job" else "same-release-batch"
    return mode, int(match.group(2))


def selected(rows: tuple[JobRow, ...], task_id: str) -> tuple[JobRow, ...]:
    return tuple(row for row in rows if row.task_id == task_id)


def main() -> None:
    bundle = Path(__file__).resolve().parent
    paths = tuple((bundle / "raw").glob("*.csv"))
    if len(paths) != 10:
        raise AnalysisError("expected exactly ten raw CSV files")
    frames = {path_key(path): read_rows(path) for path in paths}
    if set(frames) != {(mode, repetition) for mode in MODES for repetition in range(1, 6)}:
        raise AnalysisError("mode/repetition matrix is incomplete")
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    by_run: list[dict] = []
    by_mode: list[dict] = []
    by_mode_task: list[dict] = []
    by_mode_repetition_task: list[dict] = []
    for mode in MODES:
        pooled = tuple(row for repetition in range(1, 6) for row in frames[(mode, repetition)])
        evidence = [group_evidence(frames[(mode, repetition)]) for repetition in range(1, 6)]
        by_mode.append({
            "admission_mode": mode,
            **summarize(pooled),
            "release_group_count": sum(item["release_group_count"] for item in evidence),
            "complete_release_group_count": sum(item["complete_release_group_count"] for item in evidence),
            "b_start_before_c_enqueue_count": sum(item["b_start_before_c_enqueue_count"] for item in evidence),
            "c_miss_with_b_start_before_c_enqueue_count": sum(item["c_miss_with_b_start_before_c_enqueue_count"] for item in evidence),
        })
        for task_id in TASKS:
            by_mode_task.append({"admission_mode": mode, "task_id": task_id, **summarize(selected(pooled, task_id))})
        for repetition in range(1, 6):
            rows = frames[(mode, repetition)]
            run_evidence = group_evidence(rows)
            per_task = []
            for task_id in TASKS:
                metrics = {"admission_mode": mode, "repetition": repetition, "task_id": task_id, **summarize(selected(rows, task_id))}
                by_mode_repetition_task.append(metrics)
                per_task.append(metrics)
            by_run.append({
                "admission_mode": mode,
                "repetition": repetition,
                **summarize(rows),
                **run_evidence,
                "per_task": per_task,
            })
    source_runs = metadata["source_runs"]
    print(json.dumps({
        "analysis_version": "sw03-batch-edf-w1-rpt5-v1",
        "percentile_rule": "sort ascending; index=floor((n-1)*p/100)",
        "queue_wait_definition": "dequeue_ns - enqueue_ns",
        "complete_group_definition": "For one sequence, max(A/B/C enqueue_event_sequence) < min(A/B/C dequeue_event_sequence).",
        "overlap_definition": "For one sequence, B worker_start_event_sequence < C enqueue_event_sequence.",
        "by_mode": by_mode,
        "by_mode_task": by_mode_task,
        "by_mode_repetition_task": by_mode_repetition_task,
        "by_run": by_run,
        "run_order": [
            {"execution_order": run["execution_order"], "run_id": run["run_id"]}
            for run in source_runs
        ],
        "integrity": {
            "source_runs": len(source_runs),
            "rows": sum(len(rows) for rows in frames.values()),
            "trace_event_count": sum(run["trace"]["event_count"] for run in source_runs),
            "trace_loss_count": sum(run["trace"]["loss_count"] for run in source_runs),
            "missing_trace_rows": sum(row.stage_status != "COMPLETE" for rows in frames.values() for row in rows),
            "telemetry_incomplete_rows": sum(row.telemetry_status != "COMPLETE" for rows in frames.values() for row in rows),
        },
    }, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
