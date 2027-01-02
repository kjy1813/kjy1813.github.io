#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline analyze_correction.py

from __future__ import annotations

import csv
import hashlib
import json
import sqlite3
from collections import defaultdict
from pathlib import Path
from statistics import median
from typing import Final

from corrected_overlap import CpuTimingRow, EvidenceError, LaunchRecord, common_offset_bounds, lower_percentile, map_launch

CORRECTION: Final = Path(__file__).resolve().parent
ROOT: Final = CORRECTION.parents[1]
SQLITE: Final = ROOT / "profiler" / "RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE-nsys.sqlite"
CSV_FIELDS: Final = (
    "run_id", "condition", "sequence", "gpu_pid", "correlation_id",
    "submit_start_ns", "submit_end_ns", "profiler_api_start_ns", "profiler_api_end_ns",
    "profiler_kernel_start_ns", "profiler_kernel_end_ns", "common_offset_lower_ns",
    "common_offset_upper_ns", "mapped_api_start_lower_ns", "mapped_api_start_upper_ns",
    "mapped_kernel_start_lower_ns", "mapped_kernel_start_upper_ns", "mapped_kernel_end_lower_ns",
    "mapped_kernel_end_upper_ns", "profiler_kernel_duration_ns", "cuda_event_kernel_duration_ns",
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open(encoding="utf-8", newline="") as source:
        return list(csv.DictReader(source))


def read_profiler() -> tuple[list[int], list[int], dict[int, list[tuple[int, int, int, int, int]]], list[str]]:
    connection = sqlite3.connect(f"file:{SQLITE}?mode=ro", uri=True)
    try:
        cpu_pids = [row[0] for row in connection.execute(
            "SELECT pid FROM PROCESSES WHERE name = 'runtime_baselin' ORDER BY pid"
        )]
        gpu_pids = [row[0] for row in connection.execute(
            "SELECT pid FROM PROCESSES WHERE name = 'runtime_content' ORDER BY pid"
        )]
        query = """
            SELECT p.pid, k.start, k.end, r.start, r.end, k.correlationId
            FROM CUPTI_ACTIVITY_KIND_KERNEL AS k
            JOIN PROCESSES AS p ON p.globalPid = k.globalPid
            JOIN CUPTI_ACTIVITY_KIND_RUNTIME AS r
              ON r.correlationId = k.correlationId
             AND ((r.globalTid >> 24) & 16777215) = p.pid
            JOIN StringIds AS api_names ON api_names.id = r.nameId
            WHERE api_names.value = 'cudaLaunchKernel_v7000'
            ORDER BY p.pid, k.start
        """
        launches: dict[int, list[tuple[int, int, int, int, int]]] = defaultdict(list)
        for pid, kernel_start, kernel_end, api_start, api_end, correlation_id in connection.execute(query):
            launches[pid].append((kernel_start, kernel_end, api_start, api_end, correlation_id))
        tables = [row[0] for row in connection.execute(
            "SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE '%SCHED%' ORDER BY name"
        )]
        return cpu_pids, gpu_pids, dict(launches), tables
    finally:
        connection.close()


def audit_manifest() -> tuple[int, int]:
    manifest = json.loads((ROOT / "manifest.json").read_text(encoding="utf-8"))
    expected: dict[str, str] = manifest["artifacts_sha256"]
    mismatches = sum(sha256(ROOT / relative) != digest for relative, digest in expected.items())
    return len(expected), mismatches


def main() -> int:
    run_directories = sorted(path for path in (ROOT / "data").iterdir() if path.is_dir())
    cpu_pids, gpu_pids, profiler_by_pid, scheduler_tables = read_profiler()
    if len(run_directories) != 32 or len(cpu_pids) != 32 or len(gpu_pids) != 24:
        raise EvidenceError("profiler process count does not match the frozen campaign")

    gpu_runs = [path for path in run_directories if not path.name.endswith("cpu-only")]
    gpu_pid_by_run = dict(zip((path.name for path in gpu_runs), gpu_pids, strict=True))
    response_p99: dict[str, int] = {}
    cpu_rows: list[CpuTimingRow] = []
    for directory in run_directories:
        rows = read_csv(directory / "cpu.csv")
        response_p99[directory.name] = lower_percentile(tuple(int(row["response_ns"]) for row in rows), 99).value
        cpu_rows.extend(CpuTimingRow(
            worker_start_ns=int(row["worker_start_ns"]),
            work_completion_ns=int(row["work_completion_ns"]),
            trace_terminal_ns=int(row["trace_terminal_ns"]),
            worker_wall_interval_ns=int(row["worker_wall_interval_ns"]),
            worker_thread_cpu_interval_ns=int(row["worker_thread_cpu_interval_ns"]),
        ) for row in rows)

    launch_rows: list[dict[str, int | str]] = []
    run_envelopes: list[dict[str, int | str]] = []
    for directory in gpu_runs:
        condition = directory.name.split("-", 2)[2]
        if condition == "host-control":
            continue
        pid = gpu_pid_by_run[directory.name]
        gpu_rows = sorted(read_csv(directory / "gpu.csv"), key=lambda row: int(row["sequence"]))
        profiler_rows = profiler_by_pid.get(pid, [])
        if len(gpu_rows) != 160 or len(profiler_rows) != 160:
            raise EvidenceError(f"launch count mismatch for {directory.name}")
        launches = tuple(LaunchRecord(
            sequence=int(gpu_row["sequence"]),
            api_start_ns=profiler[2],
            api_end_ns=profiler[3],
            submit_start_ns=int(gpu_row["submit_start_ns"]),
            submit_end_ns=int(gpu_row["submit_end_ns"]),
            kernel_start_ns=profiler[0],
            kernel_end_ns=profiler[1],
            correlation_id=profiler[4],
        ) for gpu_row, profiler in zip(gpu_rows, profiler_rows, strict=True))
        bounds = common_offset_bounds(launches)
        run_envelopes.append({
            "run_id": directory.name,
            "condition": condition,
            "gpu_pid": pid,
            "launch_count": len(launches),
            "common_offset_lower_ns": bounds.lower_ns,
            "common_offset_upper_ns": bounds.upper_ns,
            "common_offset_width_ns": bounds.upper_ns - bounds.lower_ns,
            "execution_overlap_status": "UNPROVEN",
        })
        for launch, gpu_row in zip(launches, gpu_rows, strict=True):
            mapped = map_launch(launch, bounds)
            launch_rows.append(dict(zip(CSV_FIELDS, (
                directory.name, condition, launch.sequence, pid, launch.correlation_id,
                launch.submit_start_ns, launch.submit_end_ns, launch.api_start_ns, launch.api_end_ns,
                launch.kernel_start_ns, launch.kernel_end_ns, bounds.lower_ns, bounds.upper_ns,
                mapped.api_start_lower_ns, mapped.api_start_upper_ns, mapped.kernel_start_lower_ns,
                mapped.kernel_start_upper_ns, mapped.kernel_end_lower_ns, mapped.kernel_end_upper_ns,
                launch.kernel_end_ns - launch.kernel_start_ns, int(gpu_row["kernel_event_ns"]),
            ), strict=True)))

    with (CORRECTION / "per-launch-bounds.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=CSV_FIELDS)
        writer.writeheader()
        writer.writerows(launch_rows)

    comparisons: dict[str, dict[str, int | float | list[int] | list[float] | str | bool]] = {}
    for condition in ("gpu-compute", "gpu-memory"):
        differences: list[int] = []
        relative: list[float] = []
        for block in range(1, 9):
            prefix = f"b{block:02d}-"
            host = next(name for name in response_p99 if name.startswith(prefix) and name.endswith("host-control"))
            intervention = next(name for name in response_p99 if name.startswith(prefix) and name.endswith(condition))
            difference = response_p99[intervention] - response_p99[host]
            differences.append(difference)
            relative.append(difference / response_p99[host])
        comparisons[condition] = {
            "paired_response_p99_difference_ns": differences,
            "paired_response_p99_relative_difference": relative,
            "median_difference_ns": median(differences),
            "median_relative_difference": median(relative),
            "positive_blocks": sum(value > 0 for value in differences),
            "actual_execution_overlap_status": "UNPROVEN",
            "original_overlap_repetition_count_status": "SUPERSEDED_INVALID_DERIVATION",
            "contention_gate_pass": False,
        }

    audits = [row.alignment_audit() for row in cpu_rows]
    artifact_count, artifact_mismatches = audit_manifest()
    result = {
        "schema_version": 1,
        "correction_revision": 1,
        "analysis_classification": "POST_HOC_REANALYSIS_NOT_PREREGISTERED",
        "campaign_id": ROOT.name,
        "supersedes": ["summary.md actual-overlap claims", "overlap-analysis.json overlap proof counts"],
        "original_files_modified": False,
        "rerun_performed": False,
        "cpu_alignment_audit": {
            "row_count": len(cpu_rows),
            "thread_cpu_exceeds_work_wall_rows": sum(audit.work_window_excess_ns > 0 for audit in audits),
            "thread_cpu_exceeds_trace_wall_rows": sum(audit.trace_window_excess_ns > 0 for audit in audits),
            "aligned_execution_bound_rows": 0,
            "status": "UNUSABLE_FOR_CPU_EXECUTION_OVERLAP_PROOF",
        },
        "profiler_scheduler_tables": scheduler_tables,
        "original_preregistered_scheduler_overlap_gate": "NOT_PASSED_SCHEDULER_RECORDS_ABSENT",
        "post_hoc_device_envelope": {
            "classification": "POST_HOC_ONLY",
            "method": "constant per-process profiler-to-CLOCK_MONOTONIC offset intersection from all 160 launch brackets",
            "assumption": "ordered application launches and profiler kernels are one-to-one and clock offset is constant during each process",
            "launch_count": len(launch_rows),
            "runs": run_envelopes,
        },
        "execution_overlap": {
            "status": "UNPROVEN",
            "supportable_proven_pair_count": None,
            "supportable_proven_repetition_count": None,
            "reason": "no scheduler records and terminal thread-CPU samples lack an enclosing monotonic endpoint",
        },
        "percentile_definition": {
            "endpoint": "result_delivery_ns - scheduled_release_ns",
            "population_per_run": 90,
            "sort_order": "ascending",
            "percent": 99,
            "index_rule": "floor((n - 1) * 99 / 100)",
            "index_zero_based": 88,
            "interpolation": "none",
            "exclusions": "none",
        },
        "comparisons": comparisons,
        "adaptive_prerequisite_met": False,
        "adaptive_block_reason": "both arms have 5/8 positive blocks and median relative p99 increases below 5%; overlap is additionally unproven",
        "original_manifest_audit": {"artifact_count": artifact_count, "mismatches": artifact_mismatches},
        "source_hashes": {
            "manifest.json": sha256(ROOT / "manifest.json"),
            "summary.md": sha256(ROOT / "summary.md"),
            "analyze_overlap.py": sha256(ROOT / "analyze_overlap.py"),
            "overlap-analysis.json": sha256(ROOT / "overlap-analysis.json"),
            "profiler_sqlite": sha256(SQLITE),
        },
    }
    (CORRECTION / "corrected-analysis.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
