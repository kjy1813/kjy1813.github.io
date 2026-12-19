#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline analyze_calibration.py RUN_DIR LOCAL_PROFILE_DIR OUTPUT_JSON

from __future__ import annotations

import csv
import hashlib
import json
import math
import re
import sqlite3
import sys
from contextlib import closing
from dataclasses import dataclass
from pathlib import Path
from typing import Final, TypedDict

PERIOD_NS: Final = 20_000_000
OPERATIONS: Final = 12
WINDOW_NS: Final = PERIOD_NS * OPERATIONS
DATA_BYTES: Final = 16 * 1024 * 1024


@dataclass(frozen=True, slots=True)
class Interval:
    start_ns: int
    end_ns: int


@dataclass(frozen=True, slots=True)
class ConditionSpec:
    label: str
    target_percent: int
    mode: str
    work_parameter: int
    unprofiled_stem: str
    logical_bytes_per_kernel: int


class Distribution(TypedDict):
    count: int
    minimum: int
    median: float
    p95: int
    maximum: int


class ConditionSummary(TypedDict):
    label: str
    mode: str
    target_percent: int
    work_parameter: int
    logical_bytes_per_kernel: int
    logical_bytes_total: int
    profiler_off_event_ns: Distribution
    profiler_off_busy_percent_median: float
    profiler_off_release_lateness_ns: Distribution
    profiler_off_submit_ns: Distribution
    profiler_off_elapsed_ns: int
    profiler_on_kernel_ns: Distribution
    profiler_on_kernel_start_period_ns: Distribution
    profiler_on_kernel_union_ns: int
    profiler_on_kernel_busy_percent: float
    profiler_on_period_budget_exceed_count: int
    profiler_on_elapsed_ns: int
    profiler_sqlite_sha256: str
    profiler_report_sha256: str


class Analysis(TypedDict):
    schema_version: int
    run_id: str
    nominal_period_ns: int
    nominal_frequency_hz: int
    operations_per_condition: int
    nominal_window_ns: int
    profiler_on_condition_count: int
    profiler_off_gpu_attempt_count: int
    profiler_on_kernel_count: int
    target_90_status: str
    maximum_observed_temperature_c: float
    conditions: list[ConditionSummary]
    inference_limits: list[str]


SPECS: Final = (
    ConditionSpec("gpu-compute-10", 10, "gpu-compute", 14336, "gpu-compute-10-initial", 2 * DATA_BYTES),
    ConditionSpec("gpu-memory-10", 10, "gpu-memory", 4, "gpu-memory-10-initial", 2 * DATA_BYTES * 4),
    ConditionSpec("gpu-compute-30", 30, "gpu-compute", 43008, "gpu-compute-30-initial", 2 * DATA_BYTES),
    ConditionSpec("gpu-memory-30", 30, "gpu-memory", 12, "gpu-memory-30-initial", 2 * DATA_BYTES * 12),
    ConditionSpec("gpu-compute-60", 60, "gpu-compute", 86016, "gpu-compute-60-initial", 2 * DATA_BYTES),
    ConditionSpec("gpu-memory-60", 60, "gpu-memory", 24, "gpu-memory-60-initial", 2 * DATA_BYTES * 24),
    ConditionSpec("gpu-compute-90", 90, "gpu-compute", 250836, "gpu-compute-90-adjusted", 2 * DATA_BYTES),
    ConditionSpec("gpu-memory-90", 90, "gpu-memory", 69, "gpu-memory-90-adjusted", 2 * DATA_BYTES * 69),
)


def interval_union_ns(intervals: tuple[Interval, ...]) -> int:
    ordered = sorted(intervals, key=lambda interval: interval.start_ns)
    if not ordered:
        return 0
    union_ns = 0
    current_start = ordered[0].start_ns
    current_end = ordered[0].end_ns
    for interval in ordered[1:]:
        if interval.start_ns <= current_end:
            current_end = max(current_end, interval.end_ns)
        else:
            union_ns += current_end - current_start
            current_start = interval.start_ns
            current_end = interval.end_ns
    return union_ns + current_end - current_start


def distribution(values: list[int]) -> Distribution:
    ordered = sorted(values)
    return {
        "count": len(ordered),
        "minimum": ordered[0],
        "median": (ordered[(len(ordered) - 1) // 2] + ordered[len(ordered) // 2]) / 2,
        "p95": ordered[math.ceil(len(ordered) * 0.95) - 1],
        "maximum": ordered[-1],
    }


def csv_values(path: Path, column: str) -> list[int]:
    with path.open(encoding="utf-8", newline="") as source:
        rows = csv.reader(source)
        header = next(rows)
        column_index = header.index(column)
        return [int(row[column_index]) for row in rows]


def metadata_value(path: Path, key: str) -> int:
    entries = dict(line.rstrip("\n").split("=", 1) for line in path.read_text(encoding="utf-8").splitlines())
    return int(entries[key])


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while chunk := source.read(1024 * 1024):
            digest.update(chunk)
    return digest.hexdigest()


def kernel_intervals(path: Path) -> tuple[Interval, ...]:
    uri = f"file:{path}?mode=ro"
    with closing(sqlite3.connect(uri, uri=True)) as connection:
        rows = connection.execute("SELECT start, end FROM CUPTI_ACTIVITY_KIND_KERNEL ORDER BY start").fetchall()
    return tuple(Interval(start_ns=int(start), end_ns=int(end)) for start, end in rows)


def summarize_condition(run_dir: Path, profile_dir: Path, spec: ConditionSpec) -> ConditionSummary:
    raw_dir = run_dir / "raw"
    unprofiled_csv = raw_dir / f"{spec.unprofiled_stem}-gpu.csv"
    intervals = kernel_intervals(profile_dir / f"{spec.label}.sqlite")
    event_values = csv_values(unprofiled_csv, "kernel_event_ns")
    releases = csv_values(unprofiled_csv, "release_ns")
    scheduled = csv_values(unprofiled_csv, "scheduled_ns")
    submits_start = csv_values(unprofiled_csv, "submit_start_ns")
    submits_end = csv_values(unprofiled_csv, "submit_end_ns")
    kernel_durations = [interval.end_ns - interval.start_ns for interval in intervals]
    kernel_starts = [interval.start_ns for interval in intervals]
    return {
        "label": spec.label,
        "mode": spec.mode,
        "target_percent": spec.target_percent,
        "work_parameter": spec.work_parameter,
        "logical_bytes_per_kernel": spec.logical_bytes_per_kernel,
        "logical_bytes_total": spec.logical_bytes_per_kernel * OPERATIONS,
        "profiler_off_event_ns": distribution(event_values),
        "profiler_off_busy_percent_median": distribution(event_values)["median"] / PERIOD_NS * 100,
        "profiler_off_release_lateness_ns": distribution([release - planned for release, planned in zip(releases, scheduled, strict=True)]),
        "profiler_off_submit_ns": distribution([end - start for start, end in zip(submits_start, submits_end, strict=True)]),
        "profiler_off_elapsed_ns": metadata_value(raw_dir / f"{spec.unprofiled_stem}-meta.txt", "elapsed_ns"),
        "profiler_on_kernel_ns": distribution(kernel_durations),
        "profiler_on_kernel_start_period_ns": distribution([end - start for start, end in zip(kernel_starts, kernel_starts[1:], strict=False)]),
        "profiler_on_kernel_union_ns": interval_union_ns(intervals),
        "profiler_on_kernel_busy_percent": interval_union_ns(intervals) / WINDOW_NS * 100,
        "profiler_on_period_budget_exceed_count": sum(duration > PERIOD_NS for duration in kernel_durations),
        "profiler_on_elapsed_ns": metadata_value(raw_dir / f"{spec.label}-profiled-meta.txt", "elapsed_ns"),
        "profiler_sqlite_sha256": file_sha256(profile_dir / f"{spec.label}.sqlite"),
        "profiler_report_sha256": file_sha256(profile_dir / f"{spec.label}.nsys-rep"),
    }


def maximum_temperature_c(raw_dir: Path) -> float:
    values: list[float] = []
    for path in (*raw_dir.glob("*-telemetry.csv"), raw_dir / "safety-point-samples.log"):
        values.extend(float(value) for value in re.findall(r"\w+@([0-9.]+)C", path.read_text(encoding="utf-8")))
    return max(values)


def main() -> int:
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} RUN_DIR LOCAL_PROFILE_DIR OUTPUT_JSON", file=sys.stderr)
        return 64
    run_dir = Path(sys.argv[1]).resolve()
    profile_dir = Path(sys.argv[2])
    summaries = [summarize_condition(run_dir, profile_dir, spec) for spec in SPECS]
    analysis: Analysis = {
        "schema_version": 1,
        "run_id": run_dir.name,
        "nominal_period_ns": PERIOD_NS,
        "nominal_frequency_hz": 50,
        "operations_per_condition": OPERATIONS,
        "nominal_window_ns": WINDOW_NS,
        "profiler_on_condition_count": len(summaries),
        "profiler_off_gpu_attempt_count": 11,
        "profiler_on_kernel_count": sum(summary["profiler_on_kernel_ns"]["count"] for summary in summaries),
        "target_90_status": "NOT_ACHIEVED_WITHIN_ONE_PREREGISTERED_ADJUSTMENT",
        "maximum_observed_temperature_c": maximum_temperature_c(run_dir / "raw"),
        "conditions": summaries,
        "inference_limits": [
            "Kernel union is device-busy time only; no CPU scheduling or execution overlap is inferred.",
            "Profiler-on and profiler-off executions are single fixed-order observations, not an overhead estimate.",
            "Logical access bytes are algorithmic reads and writes, not measured DRAM traffic.",
            "Profiler and host clocks are not aligned or subtracted across domains.",
        ],
    }
    Path(sys.argv[3]).write_text(json.dumps(analysis, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
