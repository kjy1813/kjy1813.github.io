#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline analyze_overlap.py

from __future__ import annotations

import csv
import json
import sqlite3
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
from statistics import median
from typing import Final

ROOT: Final = Path(__file__).resolve().parent
SQLITE: Final = ROOT / "profiler" / "RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE-nsys.sqlite"


@dataclass(frozen=True, slots=True)
class CpuInterval:
    start_ns: int
    end_ns: int
    thread_cpu_ns: int

    @property
    def non_running_upper_bound_ns(self) -> int:
        return max(0, self.end_ns - self.start_ns - self.thread_cpu_ns)


@dataclass(frozen=True, slots=True)
class Kernel:
    start_ns: int
    end_ns: int
    api_start_ns: int
    name: str


@dataclass(frozen=True, slots=True)
class EvidenceError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


def overlap_ns(left_start: int, left_end: int, right_start: int, right_end: int) -> int:
    return max(0, min(left_end, right_end) - max(left_start, right_start))


def read_cpu(directory: Path) -> tuple[list[CpuInterval], int]:
    with (directory / "cpu.csv").open(encoding="utf-8", newline="") as source:
        rows = list(csv.DictReader(source))
    intervals = [
        CpuInterval(
            int(row["worker_start_ns"]),
            int(row["work_completion_ns"]),
            int(row["worker_thread_cpu_interval_ns"]),
        )
        for row in rows
    ]
    responses = sorted(int(row["response_ns"]) for row in rows)
    return intervals, responses[(len(responses) - 1) * 99 // 100]


def read_submissions(directory: Path) -> list[tuple[int, int]]:
    with (directory / "gpu.csv").open(encoding="utf-8", newline="") as source:
        rows = sorted(csv.DictReader(source), key=lambda row: int(row["sequence"]))
    return [(int(row["submit_start_ns"]), int(row["submit_end_ns"])) for row in rows]


def read_profiler() -> tuple[list[int], list[int], dict[int, list[Kernel]]]:
    connection = sqlite3.connect(f"file:{SQLITE}?mode=ro", uri=True)
    try:
        cpu_pids = [row[0] for row in connection.execute(
            "SELECT pid FROM PROCESSES WHERE name = 'runtime_baselin' ORDER BY pid"
        )]
        gpu_pids = [row[0] for row in connection.execute(
            "SELECT pid FROM PROCESSES WHERE name = 'runtime_content' ORDER BY pid"
        )]
        query = """
            SELECT p.pid, k.start, k.end, r.start, names.value
            FROM CUPTI_ACTIVITY_KIND_KERNEL AS k
            JOIN PROCESSES AS p ON p.globalPid = k.globalPid
            JOIN CUPTI_ACTIVITY_KIND_RUNTIME AS r
              ON r.correlationId = k.correlationId
             AND ((r.globalTid >> 24) & 16777215) = p.pid
            JOIN StringIds AS api_names ON api_names.id = r.nameId
            JOIN StringIds AS names ON names.id = k.demangledName
            WHERE api_names.value = 'cudaLaunchKernel_v7000'
            ORDER BY p.pid, k.start
        """
        kernels: dict[int, list[Kernel]] = defaultdict(list)
        for pid, start, end, api_start, name in connection.execute(query):
            kernels[pid].append(Kernel(start, end, api_start, name))
        return cpu_pids, gpu_pids, dict(kernels)
    finally:
        connection.close()


def main() -> int:
    run_directories = sorted(path for path in (ROOT / "data").iterdir() if path.is_dir())
    cpu_pids, gpu_pids, kernels_by_pid = read_profiler()
    if len(run_directories) != 32 or len(cpu_pids) != 32 or len(gpu_pids) != 24:
        raise EvidenceError("profiler process count does not match the frozen 32-run campaign")

    cpu_pid_by_run = dict(zip((path.name for path in run_directories), cpu_pids, strict=True))
    gpu_runs = [path for path in run_directories if not path.name.endswith("cpu-only")]
    gpu_pid_by_run = dict(zip((path.name for path in gpu_runs), gpu_pids, strict=True))
    response_p99 = {path.name: read_cpu(path)[1] for path in run_directories}
    overlap_records: list[dict[str, int | str | bool]] = []

    for directory in gpu_runs:
        condition = directory.name.split("-", 2)[2]
        if condition == "host-control":
            continue
        pid = gpu_pid_by_run[directory.name]
        kernels = kernels_by_pid.get(pid, [])
        submissions = read_submissions(directory)
        cpu_intervals = read_cpu(directory)[0]
        if len(kernels) != 160 or len(submissions) != 160:
            raise EvidenceError(f"kernel/submission count mismatch for {directory.name}")
        offset_lower = max(submit_start - kernel.api_start_ns for kernel, (submit_start, _) in zip(kernels, submissions, strict=True))
        offset_upper = min(submit_end - kernel.api_start_ns for kernel, (_, submit_end) in zip(kernels, submissions, strict=True))
        if offset_lower > offset_upper:
            raise EvidenceError(f"no common profiler-to-monotonic offset for {directory.name}")

        proven_pairs = 0
        maximum_minimum_overlap = 0
        for kernel in kernels:
            for cpu_interval in cpu_intervals:
                overlap_at_lower = overlap_ns(
                    kernel.start_ns + offset_lower,
                    kernel.end_ns + offset_lower,
                    cpu_interval.start_ns,
                    cpu_interval.end_ns,
                )
                overlap_at_upper = overlap_ns(
                    kernel.start_ns + offset_upper,
                    kernel.end_ns + offset_upper,
                    cpu_interval.start_ns,
                    cpu_interval.end_ns,
                )
                minimum_overlap = min(overlap_at_lower, overlap_at_upper)
                maximum_minimum_overlap = max(maximum_minimum_overlap, minimum_overlap)
                if minimum_overlap > cpu_interval.non_running_upper_bound_ns:
                    proven_pairs += 1
        overlap_records.append({
            "run_id": directory.name,
            "condition": condition,
            "cpu_pid": cpu_pid_by_run[directory.name],
            "gpu_pid": pid,
            "kernel_count": len(kernels),
            "common_offset_width_ns": offset_upper - offset_lower,
            "proven_kernel_cpu_execution_pairs": proven_pairs,
            "maximum_guaranteed_wall_overlap_ns": maximum_minimum_overlap,
            "actual_execution_overlap_proven": proven_pairs > 0,
        })

    comparisons: dict[str, dict[str, int | float | list[int] | list[float] | bool]] = {}
    for condition in ("gpu-compute", "gpu-memory"):
        absolute_differences: list[int] = []
        relative_differences: list[float] = []
        for block in range(1, 9):
            prefix = f"b{block:02d}-"
            host_run = next(name for name in response_p99 if name.startswith(prefix) and name.endswith("host-control"))
            gpu_run = next(name for name in response_p99 if name.startswith(prefix) and name.endswith(condition))
            difference = response_p99[gpu_run] - response_p99[host_run]
            absolute_differences.append(difference)
            relative_differences.append(difference / response_p99[host_run])
        condition_overlaps = [record for record in overlap_records if record["condition"] == condition]
        comparisons[condition] = {
            "paired_response_p99_difference_ns": absolute_differences,
            "paired_response_p99_relative_difference": relative_differences,
            "median_difference_ns": median(absolute_differences),
            "median_relative_difference": median(relative_differences),
            "positive_blocks": sum(value > 0 for value in absolute_differences),
            "overlap_proven_repetitions": sum(record["actual_execution_overlap_proven"] is True for record in condition_overlaps),
            "contention_gate_pass": (
                all(record["actual_execution_overlap_proven"] is True for record in condition_overlaps)
                and sum(value > 0 for value in absolute_differences) >= 7
                and median(relative_differences) >= 0.05
            ),
        }

    run_records = json.loads((ROOT / "run-records.json").read_text(encoding="utf-8"))
    control_gates_pass = len(run_records) == 32 and all(not record["validity_errors"] for record in run_records)
    result = {
        "schema_version": 1,
        "campaign_id": ROOT.name,
        "control_gates_pass": control_gates_pass,
        "run_count": len(run_records),
        "profiler_kernel_count": sum(len(value) for value in kernels_by_pid.values()),
        "profiler_scheduler_table_present": False,
        "overlap_method": "Common per-process CUDA-launch clock-offset bounds plus CPU thread-time lower bound",
        "overlap_limit": "Nsight process-tree CPU context-switch tables were absent; proof requires guaranteed kernel/worker-wall intersection to exceed the worker interval's full non-running upper bound",
        "overlap_records": overlap_records,
        "comparisons": comparisons,
        "adaptive_prerequisite_met": control_gates_pass and any(value["contention_gate_pass"] is True for value in comparisons.values()),
    }
    (ROOT / "overlap-analysis.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
