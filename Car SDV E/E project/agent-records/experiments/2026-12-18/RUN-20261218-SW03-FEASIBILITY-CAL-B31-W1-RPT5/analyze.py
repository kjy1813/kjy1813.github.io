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
from collections import Counter
from dataclasses import asdict
from pathlib import Path
from typing import Final, Literal

from analysis_core import AnalysisError, DecisionStats, JobRow, analyze_decisions, read_rows, summarize

Policy = Literal["fifo", "static-priority", "edf"]
POLICIES: Final[tuple[Policy, ...]] = ("fifo", "static-priority", "edf")
TASKS: Final[tuple[str, str, str]] = ("A", "B", "C")
TARGETS: Final[dict[str, int]] = {"A": 600_000, "B": 1_400_000, "C": 800_000}
ITERATION_TASK: Final[dict[int, str]] = {90_000: "A", 210_000: "B", 120_000: "C"}
FEASIBLE_NAME: Final[re.Pattern[str]] = re.compile(
    r"SW03-FEASIBLE-(fifo|static-priority|edf)-W1-R([1-5])-20261218\.csv"
)
CALIBRATION_NAME: Final[re.Pattern[str]] = re.compile(
    r"SW03-CAL-(90000|210000|120000)-B31-20261218\.csv"
)


def source_run(row: JobRow) -> str:
    return row.job_id.split(":", maxsplit=1)[0]


def feasible_key(path: Path) -> tuple[Policy, int]:
    match = FEASIBLE_NAME.fullmatch(path.name)
    if match is None:
        raise AnalysisError(f"unexpected feasible filename: {path.name}")
    policy_text = match.group(1)
    policy_lookup: Final[dict[str, Policy]] = {
        "fifo": "fifo", "static-priority": "static-priority", "edf": "edf",
    }
    policy = policy_lookup[policy_text]
    return policy, int(match.group(2))


def calibration_key(path: Path) -> tuple[int, str]:
    match = CALIBRATION_NAME.fullmatch(path.name)
    if match is None:
        raise AnalysisError(f"unexpected calibration filename: {path.name}")
    iterations = int(match.group(1))
    return iterations, ITERATION_TASK[iterations]


def aggregate_decisions(results: tuple[DecisionStats, ...]) -> dict[str, int | list[dict[str, str | int | list[str] | dict[str, str]]]]:
    totals: Counter[str] = Counter()
    examples: list[dict[str, str | int | list[str] | dict[str, str]]] = []
    for result in results:
        totals.update({
            "total_dequeues": result.total_dequeues,
            "backlogged_dequeues": result.backlogged_dequeues,
            "two_candidate_dequeues": result.two_candidate_dequeues,
            "three_or_more_candidate_dequeues": result.three_or_more_candidate_dequeues,
            "triple_pending_dequeues": result.triple_pending_dequeues,
            "actual_matches_fifo": result.actual_matches_fifo,
            "actual_matches_static_priority": result.actual_matches_static_priority,
            "actual_matches_edf": result.actual_matches_edf,
            "three_distinct_prediction_cases": result.three_distinct_prediction_cases,
            "three_distinct_actual_fifo": result.three_distinct_actual_fifo,
            "three_distinct_actual_static_priority": result.three_distinct_actual_static_priority,
            "three_distinct_actual_edf": result.three_distinct_actual_edf,
            "three_distinct_actual_other": result.three_distinct_actual_other,
        })
        for example in result.examples:
            encoded = asdict(example)
            examples.append({
                "chosen_job": str(encoded["chosen_job"]),
                "dequeue_event_sequence": int(encoded["dequeue_event_sequence"]),
                "candidate_jobs": list(encoded["candidate_jobs"]),
                "predictions": dict(encoded["predictions"]),
            })
    return dict(sorted(totals.items())) | {"examples": examples[:5]}


def calibration_analysis(paths: tuple[Path, ...]) -> dict[str, list[dict[str, int | str | float | dict]]]:
    pooled_results: list[dict[str, int | str | float | dict]] = []
    repetition_results: list[dict[str, int | str | float | dict]] = []
    for path in sorted(paths, key=calibration_key):
        iterations, task_id = calibration_key(path)
        rows = read_rows(path)
        runs = sorted({source_run(row) for row in rows})
        for repetition, run_id in enumerate(runs, start=1):
            run_rows = tuple(row for row in rows if source_run(row) == run_id)
            repetition_results.append({
                "task_id": task_id, "work_iterations": iterations,
                "repetition": repetition, **summarize(run_rows),
            })
        metrics = summarize(rows)
        observed = metrics["handler_wall_ns"]["p50"]
        target = TARGETS[task_id]
        pooled_results.append({
            "task_id": task_id, "work_iterations": iterations, "target_ns": target,
            "target_is_ideal_model_input": True, "observed_handler_wall_p50_ns": observed,
            "p50_minus_target_ns": observed - target,
            "p50_to_target_ratio": round(observed / target, 9), **metrics,
        })
    return {"pooled_by_task": pooled_results, "by_repetition": repetition_results}


def feasibility_analysis(paths: tuple[Path, ...]) -> dict[str, list[dict]]:
    frames = {path.name: read_rows(path) for path in paths}
    policy_results: list[dict] = []
    task_results: list[dict] = []
    pooled_task_results: list[dict] = []
    run_results: list[dict] = []
    decision_results: list[dict] = []
    drift_results: list[dict] = []
    for policy in POLICIES:
        policy_paths = tuple(sorted(
            (path for path in paths if feasible_key(path)[0] == policy),
            key=lambda path: feasible_key(path)[1],
        ))
        pooled = tuple(row for path in policy_paths for row in frames[path.name])
        policy_results.append({"policy": policy, **summarize(pooled)})
        for task_id in TASKS:
            selected = tuple(row for row in pooled if row.task_id == task_id)
            pooled_task_results.append({"policy": policy, "task_id": task_id, **summarize(selected)})
        decisions: list[DecisionStats] = []
        for path in policy_paths:
            repetition = feasible_key(path)[1]
            rows = frames[path.name]
            decision = analyze_decisions(rows)
            decisions.append(decision)
            per_task = []
            for task_id in TASKS:
                selected = tuple(row for row in rows if row.task_id == task_id)
                metrics = summarize(selected)
                per_task.append({"task_id": task_id, **metrics})
                task_results.append({
                    "policy": policy, "repetition": repetition,
                    "task_id": task_id, **metrics,
                })
            run_results.append({
                "source_run": path.stem, "policy": policy, "repetition": repetition,
                **summarize(rows), "per_task": per_task,
                "decision_comparison": asdict(decision),
            })
        decision_results.append({"policy": policy, **aggregate_decisions(tuple(decisions))})
        for task_id in TASKS:
            samples = [
                result for result in task_results
                if result["policy"] == policy and result["task_id"] == task_id
            ]
            cpu_p50 = [result["worker_thread_cpu_interval_ns"]["p50"] for result in samples]
            wall_p50 = [result["handler_wall_ns"]["p50"] for result in samples]
            drift_results.append({
                "policy": policy, "task_id": task_id,
                "cpu_p50_min_ns": min(cpu_p50), "cpu_p50_max_ns": max(cpu_p50),
                "cpu_p50_span_ns": max(cpu_p50) - min(cpu_p50),
                "wall_p50_min_ns": min(wall_p50), "wall_p50_max_ns": max(wall_p50),
                "wall_p50_span_ns": max(wall_p50) - min(wall_p50),
            })
    return {
        "by_policy": policy_results, "by_policy_task": pooled_task_results,
        "by_policy_repetition_task": task_results,
        "by_run": run_results, "decision_comparison": decision_results,
        "raw_work_p50_drift_across_repetitions": drift_results,
    }


def main() -> None:
    bundle = Path(__file__).resolve().parent
    raw = bundle / "raw"
    calibration_paths = tuple(raw.glob("SW03-CAL-*.csv"))
    feasible_paths = tuple(raw.glob("SW03-FEASIBLE-*.csv"))
    if len(calibration_paths) != 3 or len(feasible_paths) != 15:
        raise AnalysisError("expected 3 calibration and 15 feasibility CSVs")
    metadata = json.loads((bundle / "source_metadata.json").read_text(encoding="utf-8"))
    print(json.dumps({
        "analysis_version": "sw03-feasibility-cal-b31-v1",
        "percentile_rule": "sort ascending; index=floor((n-1)*p/100)",
        "selection_definition": "Per source run and actual dequeue event, candidates are not-yet-dequeued rows whose enqueue event sequence is smaller. All policies predict on that same actual set; ties use minimum enqueue_order.",
        "calibration": calibration_analysis(calibration_paths),
        "feasibility": feasibility_analysis(feasible_paths),
        "integrity": {
            "source_runs": len(metadata["source_runs"]),
            "source_trace_loss_count": sum(run["trace"]["loss_count"] for run in metadata["source_runs"]),
            "source_missing_trace_runs": sum(run["trace"]["collection_status"] != "COMPLETE" for run in metadata["source_runs"]),
        },
    }, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
