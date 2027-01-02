#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_analysis.py CONDITION_DIR CONDITION

from __future__ import annotations

import csv
import json
import re
import sys
from pathlib import Path
from typing import TypedDict

from runtime_contention_contract import (
    CPU_STATUSES,
    ExpectedCondition,
    GpuRow,
    ValidationAnalysis,
    default_expected,
    read_cpu_rows,
    read_gpu_rows,
    validate_condition,
    validate_cpu,
    validate_gpu,
)


class Distribution(TypedDict):
    sample_count: int
    p50: int | float | None
    p95: int | float | None
    p99: int | float | None
    max: int | float | None
    sum: int | float


class CpuAnalysis(TypedDict):
    offered_count: int
    terminal_count: int
    conservation_ok: bool
    deadline_miss_count: int
    deadline_miss_rate: float | None
    completed_count: int
    throughput_jobs_per_second: float | None
    response_ns: Distribution
    release_jitter_ns: Distribution
    queue_ns: Distribution
    blocking_ns: Distribution


class GpuAnalysis(TypedDict):
    operation_count: int
    complete_count: int
    conservation_ok: bool
    achieved_release_rate_hz: float | None
    release_lateness_ns: Distribution
    release_overrun_count: int
    inter_release_ns: Distribution
    host_submit_ns: Distribution
    host_sync_ns: Distribution
    device_event_elapsed_ns: Distribution
    kernel_event_ns: Distribution


class HostTimelineAnalysis(TypedDict):
    gpu_slot_lifetimes_intersecting_cpu_work: int
    cpu_work_intervals_intersecting_gpu_slot_lifetimes: int
    slot_lifetime_intersection_observed: bool
    device_execution_overlap: str


class TelemetryAnalysis(TypedDict):
    total_sample_count: int
    sample_count: int
    condition_comparison_valid: bool
    scope: str
    alignment_status: str
    first_sample_ns: int | None
    last_sample_ns: int | None
    max_gap_ns: int | None
    cpu_util_percent: Distribution
    cpu_frequency_mhz: Distribution
    gr3d_util_percent: Distribution
    gr3d_frequency_mhz: Distribution
    emc_util_percent: Distribution
    emc_frequency_mhz: Distribution
    temperature_c: Distribution


class ConditionAnalysis(TypedDict):
    condition: str
    validation: ValidationAnalysis
    cpu: CpuAnalysis
    gpu: GpuAnalysis
    host_timeline: HostTimelineAnalysis
    telemetry: TelemetryAnalysis


def distribution(values: list[int] | list[float]) -> Distribution:
    if not values:
        return {"sample_count": 0, "p50": None, "p95": None, "p99": None, "max": None, "sum": 0}
    ordered = sorted(values)
    return {
        "sample_count": len(ordered),
        "p50": ordered[(len(ordered) - 1) * 50 // 100],
        "p95": ordered[(len(ordered) - 1) * 95 // 100],
        "p99": ordered[(len(ordered) - 1) * 99 // 100],
        "max": ordered[-1],
        "sum": sum(ordered),
    }


def intervals_intersect(left: tuple[int, int], right: tuple[int, int]) -> bool:
    return left[0] <= right[1] and right[0] <= left[1]


def achieved_release_rate(rows: list[GpuRow]) -> float | None:
    if len(rows) < 2:
        return None
    span_ns = int(rows[-1].release_ns - rows[0].release_ns)
    return (len(rows) - 1) * 1_000_000_000 / span_ns if span_ns > 0 else None


def analyze_telemetry(directory: Path, window: tuple[int, int] | None) -> TelemetryAnalysis:
    timestamped_path = directory / "telemetry.csv"
    timestamps: list[int] = []
    lines: list[str] = []
    total_sample_count = 0
    alignment_status = "UNALIGNED_FULL_COLLECTOR_LIFETIME"
    if timestamped_path.exists() and window is not None:
        with timestamped_path.open(encoding="utf-8", newline="") as source:
            rows = list(csv.DictReader(source))
        total_sample_count = len(rows)
        selected = [row for row in rows if window[0] <= int(row["capture_monotonic_ns"]) <= window[1]]
        timestamps = [int(row["capture_monotonic_ns"]) for row in selected]
        lines = [row["raw_line"] for row in selected]
        alignment_status = "HOST_RECEIPT_MONOTONIC_CPU_WINDOW"
    else:
        path = directory / "tegrastats.log"
        text = path.read_text(encoding="utf-8") if path.exists() else ""
        lines = [line for line in text.splitlines() if line.strip()]
        total_sample_count = len(lines)
    cpu_util: list[int] = []
    cpu_frequency: list[int] = []
    gr3d_util: list[int] = []
    gr3d_frequency: list[int] = []
    emc_util: list[int] = []
    emc_frequency: list[int] = []
    temperatures: list[float] = []
    for line in lines:
        cpu_match = re.search(r"CPU \[([^]]+)\]", line)
        if cpu_match:
            for utilization, frequency in re.findall(r"(\d+)%@(\d+)", cpu_match.group(1)):
                cpu_util.append(int(utilization))
                cpu_frequency.append(int(frequency))
        for label, utilization in re.findall(r"(GR3D_FREQ|EMC_FREQ) (\d+)%", line):
            (gr3d_util if label == "GR3D_FREQ" else emc_util).append(int(utilization))
        for label, frequency in re.findall(r"(GR3D_FREQ|EMC_FREQ) \d+%@(?:\[)?(\d+)", line):
            (gr3d_frequency if label == "GR3D_FREQ" else emc_frequency).append(int(frequency))
        temperatures.extend(float(value) for value in re.findall(r"\w+@([0-9.]+)C", line))
    return {
        "total_sample_count": total_sample_count,
        "sample_count": len(lines),
        "condition_comparison_valid": bool(timestamps),
        "scope": alignment_status,
        "alignment_status": alignment_status,
        "first_sample_ns": timestamps[0] if timestamps else None,
        "last_sample_ns": timestamps[-1] if timestamps else None,
        "max_gap_ns": max((right - left for left, right in zip(timestamps, timestamps[1:], strict=False)), default=None),
        "cpu_util_percent": distribution(cpu_util),
        "cpu_frequency_mhz": distribution(cpu_frequency),
        "gr3d_util_percent": distribution(gr3d_util),
        "gr3d_frequency_mhz": distribution(gr3d_frequency),
        "emc_util_percent": distribution(emc_util),
        "emc_frequency_mhz": distribution(emc_frequency),
        "temperature_c": distribution(temperatures),
    }


def analyze_condition(directory: Path, requested: str | ExpectedCondition) -> ConditionAnalysis:
    expected = default_expected(requested) if isinstance(requested, str) else requested
    condition = expected.condition
    cpu_rows = read_cpu_rows(directory / "cpu.csv")
    gpu_rows = read_gpu_rows(directory / "gpu.csv")
    validation = validate_condition(cpu_rows, gpu_rows, expected)
    cpu_errors = validate_cpu(cpu_rows, expected)
    gpu_errors = validate_gpu(gpu_rows, expected)
    responses = [int(row.result_delivery_ns - row.release_ns) for row in cpu_rows if row.result_delivery_ns is not None]
    queue = [int(row.dequeue_ns - row.enqueue_ns) for row in cpu_rows if row.dequeue_ns is not None and row.enqueue_ns is not None]
    blocking = [int(row.worker_start_ns - row.dequeue_ns) for row in cpu_rows if row.worker_start_ns is not None and row.dequeue_ns is not None]
    deadline_misses = sum(row.result_delivery_ns is None or row.result_delivery_ns > row.deadline_ns for row in cpu_rows)
    duration_ns = 0 if not cpu_rows else max(row.terminal_ns for row in cpu_rows) - min(row.actual_release_ns for row in cpu_rows)
    cpu_intervals = [(int(row.worker_start_ns), int(row.terminal_ns)) for row in cpu_rows if row.worker_start_ns is not None]
    gpu_intervals = [(int(row.submit_start_ns), int(row.sync_end_ns)) for row in gpu_rows]
    release_lateness = [int(row.release_ns - row.scheduled_ns) for row in gpu_rows]
    inter_release = [int(current.release_ns - previous.release_ns) for previous, current in zip(gpu_rows, gpu_rows[1:], strict=False)]
    return {
        "condition": condition,
        "validation": validation,
        "cpu": {
            "offered_count": len(cpu_rows),
            "terminal_count": sum(row.terminal_status in CPU_STATUSES for row in cpu_rows),
            "conservation_ok": not cpu_errors,
            "deadline_miss_count": deadline_misses,
            "deadline_miss_rate": deadline_misses / len(cpu_rows) if cpu_rows else None,
            "completed_count": len(responses),
            "throughput_jobs_per_second": len(responses) * 1_000_000_000 / duration_ns if duration_ns > 0 else None,
            "response_ns": distribution(responses),
            "release_jitter_ns": distribution([int(row.actual_release_ns - row.release_ns) for row in cpu_rows]),
            "queue_ns": distribution(queue),
            "blocking_ns": distribution(blocking),
        },
        "gpu": {
            "operation_count": len(gpu_rows),
            "complete_count": sum(row.status == "COMPLETE" for row in gpu_rows),
            "conservation_ok": not gpu_errors,
            "achieved_release_rate_hz": achieved_release_rate(gpu_rows),
            "release_lateness_ns": distribution(release_lateness),
            "release_overrun_count": sum(lateness > int(row.period_ns) for lateness, row in zip(release_lateness, gpu_rows, strict=True)),
            "inter_release_ns": distribution(inter_release),
            "host_submit_ns": distribution([int(row.submit_end_ns - row.submit_start_ns) for row in gpu_rows]),
            "host_sync_ns": distribution([int(row.sync_end_ns - row.sync_start_ns) for row in gpu_rows]),
            "device_event_elapsed_ns": distribution([int(row.device_event_elapsed_ns) for row in gpu_rows]),
            "kernel_event_ns": distribution([int(row.kernel_event_ns) for row in gpu_rows if row.kernel_event_ns is not None]),
        },
        "host_timeline": {
            "gpu_slot_lifetimes_intersecting_cpu_work": sum(any(intervals_intersect(gpu, cpu) for cpu in cpu_intervals) for gpu in gpu_intervals),
            "cpu_work_intervals_intersecting_gpu_slot_lifetimes": sum(any(intervals_intersect(cpu, gpu) for gpu in gpu_intervals) for cpu in cpu_intervals),
            "slot_lifetime_intersection_observed": any(intervals_intersect(cpu, gpu) for cpu in cpu_intervals for gpu in gpu_intervals),
            "device_execution_overlap": "UNPROVEN",
        },
        "telemetry": analyze_telemetry(
            directory,
            None if not cpu_rows else (min(int(row.actual_release_ns) for row in cpu_rows), max(int(row.terminal_ns) for row in cpu_rows)),
        ),
    }


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} CONDITION_DIR CONDITION", file=sys.stderr)
        return 64
    result = analyze_condition(Path(sys.argv[1]), sys.argv[2])
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if result["validation"]["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
