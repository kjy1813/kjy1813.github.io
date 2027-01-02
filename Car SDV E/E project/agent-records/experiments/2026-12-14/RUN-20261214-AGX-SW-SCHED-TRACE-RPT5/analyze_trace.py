#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy", "polars", "pyarrow"]
# ///

# ─── How to run ───
# 1. Install uv (if not installed):
#      curl -LsSf https://astral.sh/uv/install.sh | sh
# 2. Run directly (no venv, no pip install needed):
#      uv run analyze_trace.py
# 3. Or make executable and run:
#      chmod +x analyze_trace.py && ./analyze_trace.py
# ──────────────────

from __future__ import annotations

import csv
import json
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Final

import numpy as np
import polars as pl

TRACE_FILES: Final[tuple[tuple[str, str, str], ...]] = (
    ("fifo-off.csv", "FIFO", "off"),
    ("priority-off.csv", "static-priority", "off"),
    ("edf-off.csv", "EDF", "off"),
    ("edf-on.csv", "EDF", "on"),
)
REQUIRED_COLUMNS: Final[frozenset[str]] = frozenset(
    {
        "run_id",
        "response_ns",
        "actual_response_ns",
        "cpu_work_ns",
        "release_lateness_ns",
        "terminal_status",
    }
)
PERCENTILES: Final[tuple[int, int, int]] = (50, 95, 99)


@dataclass(frozen=True, slots=True)
class Distribution:
    p50: int
    p95: int
    p99: int
    max_observed: int


@dataclass(frozen=True, slots=True)
class Repetition:
    repetition: int
    median_response_ns: float


@dataclass(frozen=True, slots=True)
class TraceSummary:
    file: str
    scheduler: str
    tracing: str
    rows: int
    repetitions: tuple[Repetition, ...]
    terminal_counts: tuple[tuple[str, int], ...]
    response_ns: Distribution
    actual_response_ns: Distribution
    cpu_work_ns: Distribution
    release_lateness_ns: Distribution


@dataclass(frozen=True, slots=True)
class RawJob:
    run_id: str
    response_ns: int
    actual_response_ns: int
    cpu_work_ns: int
    release_lateness_ns: int
    terminal_status: str


@dataclass(frozen=True, slots=True)
class TraceComparison:
    paired_edf_trace_on_minus_off_median_response_ns: tuple[float, ...]
    median_delta_ns: float
    median_delta_percent_of_trace_off_pooled_median: float


def read_jobs(path: Path) -> tuple[RawJob, ...]:
    """Parse required CSV fields into typed records at the file boundary."""
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.reader(stream)
        headers = next(reader)
        missing = REQUIRED_COLUMNS.difference(headers)
        assert not missing, f"{path.name} is missing columns: {sorted(missing)}"
        indices = {column: headers.index(column) for column in REQUIRED_COLUMNS}
        return tuple(
            RawJob(
                run_id=row[indices["run_id"]],
                response_ns=int(row[indices["response_ns"]]),
                actual_response_ns=int(row[indices["actual_response_ns"]]),
                cpu_work_ns=int(row[indices["cpu_work_ns"]]),
                release_lateness_ns=int(row[indices["release_lateness_ns"]]),
                terminal_status=row[indices["terminal_status"]],
            )
            for row in reader
        )


def distribution(values: tuple[int, ...]) -> Distribution:
    """Summarize values using the project's floor-index percentile rule."""
    ordered = sorted(values)
    assert len(ordered) > 0
    indices = tuple((len(ordered) - 1) * percentile // 100 for percentile in PERCENTILES)
    return Distribution(
        p50=ordered[indices[0]],
        p95=ordered[indices[1]],
        p99=ordered[indices[2]],
        max_observed=ordered[-1],
    )


def summarize(path: Path, scheduler: str, tracing: str) -> tuple[TraceSummary, tuple[RawJob, ...]]:
    """Read one raw trace and return validated descriptive measurements."""
    frame = pl.scan_csv(path).collect()
    missing = REQUIRED_COLUMNS.difference(frame.columns)
    assert not missing, f"{path.name} is missing columns: {sorted(missing)}"
    jobs = read_jobs(path)
    run_ids = tuple(sorted({job.run_id for job in jobs}))
    assert frame.height == 50 and len(jobs) == 50, f"{path.name} must contain 50 rows"
    assert len(run_ids) == 5, f"{path.name} must contain five run IDs"
    assert all(frame.filter(pl.col("run_id") == run_id).height == 10 for run_id in run_ids)
    assert all(job.terminal_status == "LATE" for job in jobs)
    terminal_counts = (("LATE", len(jobs)),)
    run_medians = tuple(
        Repetition(
            repetition=int(run_id.rsplit("-r", maxsplit=1)[1]),
            median_response_ns=float(
                np.median(np.asarray(tuple(job.response_ns for job in jobs if job.run_id == run_id), dtype=np.int64))
            ),
        )
        for run_id in run_ids
    )
    return (
        TraceSummary(
            file=path.name,
            scheduler=scheduler,
            tracing=tracing,
            rows=frame.height,
            repetitions=run_medians,
            terminal_counts=terminal_counts,
            response_ns=distribution(tuple(job.response_ns for job in jobs)),
            actual_response_ns=distribution(tuple(job.actual_response_ns for job in jobs)),
            cpu_work_ns=distribution(tuple(job.cpu_work_ns for job in jobs)),
            release_lateness_ns=distribution(tuple(job.release_lateness_ns for job in jobs)),
        ),
        jobs,
    )


def compare_edf_trace_modes(
    trace_off: TraceSummary,
    trace_on: TraceSummary,
) -> TraceComparison:
    """Pair EDF repetition medians by repetition number, without causal claims."""
    off = tuple(sorted(trace_off.repetitions, key=lambda run: run.repetition))
    on = tuple(sorted(trace_on.repetitions, key=lambda run: run.repetition))
    assert tuple(run.repetition for run in off) == tuple(run.repetition for run in on)
    deltas = np.asarray(
        tuple(enabled.median_response_ns - disabled.median_response_ns for disabled, enabled in zip(off, on, strict=True)),
        dtype=np.float64,
    )
    return TraceComparison(
        paired_edf_trace_on_minus_off_median_response_ns=tuple(float(delta) for delta in deltas),
        median_delta_ns=float(np.median(deltas)),
        median_delta_percent_of_trace_off_pooled_median=(
            float(np.median(deltas) / trace_off.response_ns.p50 * 100)
        ),
    )


def main() -> None:
    """Print auditable pooled and per-repetition summaries as JSON."""
    run_directory = Path(__file__).parent
    results = tuple(
        summarize(run_directory / filename, scheduler, tracing)
        for filename, scheduler, tracing in TRACE_FILES
    )
    summaries = tuple(summary for summary, _ in results)
    jobs = tuple(job for _, condition_jobs in results for job in condition_jobs)
    combined = pl.concat(
        tuple(pl.scan_csv(run_directory / filename) for filename, _, _ in TRACE_FILES)
    ).collect()
    assert combined.height == len(jobs) == 200
    assert all(job.terminal_status == "LATE" for job in jobs)
    comparison = compare_edf_trace_modes(summaries[2], summaries[3])
    print(
        json.dumps(
            {
                "analysis_version": "sched-trace-summary-v1",
                "percentile_rule": "sort values ascending; index=floor((n-1)*p/100)",
                "traces": [asdict(summary) for summary in summaries],
                "all_conditions": {
                    "rows": combined.height,
                    "terminal_counts": [["LATE", len(jobs)]],
                    "response_ns": asdict(distribution(tuple(job.response_ns for job in jobs))),
                    "cpu_work_ns": asdict(distribution(tuple(job.cpu_work_ns for job in jobs))),
                    "release_lateness_ns": asdict(
                        distribution(tuple(job.release_lateness_ns for job in jobs))
                    ),
                },
                "edf_trace_comparison": asdict(comparison),
            },
            indent=2,
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    main()
