#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline test_corrected_overlap.py

from __future__ import annotations

import csv
import json
from pathlib import Path

from corrected_overlap import CpuTimingRow, LaunchRecord, common_offset_bounds, lower_percentile, map_launch

ROOT = Path(__file__).resolve().parent


def test_terminal_cpu_sample_is_not_aligned_to_work_or_trace_wall() -> None:
    row = CpuTimingRow(
        worker_start_ns=1_000,
        work_completion_ns=1_900,
        trace_terminal_ns=2_000,
        worker_wall_interval_ns=1_000,
        worker_thread_cpu_interval_ns=950,
    )

    audit = row.alignment_audit()

    assert audit.execution_bound_usable is False
    assert audit.work_window_excess_ns == 50
    assert audit.trace_window_excess_ns == 0
    assert audit.reason == "terminal thread-CPU sample has no enclosing monotonic timestamp"


def test_common_offset_bounds_intersect_every_launch_bracket() -> None:
    launches = (
        LaunchRecord(0, 10, 20, 105, 108, 150, 180, 7),
        LaunchRecord(1, 30, 40, 126, 130, 170, 200, 8),
    )

    bounds = common_offset_bounds(launches)

    assert bounds.lower_ns == 96
    assert bounds.upper_ns == 98


def test_mapped_kernel_envelope_uses_both_offset_endpoints() -> None:
    launch = LaunchRecord(3, 1_000, 1_020, 1_095, 1_099, 1_050, 1_080, 9)

    mapped = map_launch(launch, common_offset_bounds((launch,)))

    assert mapped.api_start_lower_ns == 1_095
    assert mapped.api_start_upper_ns == 1_099
    assert mapped.kernel_start_lower_ns == 1_145
    assert mapped.kernel_start_upper_ns == 1_149
    assert mapped.kernel_end_lower_ns == 1_175
    assert mapped.kernel_end_upper_ns == 1_179


def test_response_p99_uses_documented_lower_order_statistic() -> None:
    values = tuple(range(10, 910, 10))

    result = lower_percentile(values, 99)

    assert len(values) == 90
    assert result.index_zero_based == 88
    assert result.value == 890


def test_generated_correction_is_independently_auditable() -> None:
    analysis = json.loads((ROOT / "corrected-analysis.json").read_text(encoding="utf-8"))
    with (ROOT / "per-launch-bounds.csv").open(encoding="utf-8", newline="") as source:
        rows = list(csv.DictReader(source))

    assert analysis["execution_overlap"]["status"] == "UNPROVEN"
    assert analysis["original_preregistered_scheduler_overlap_gate"] == "NOT_PASSED_SCHEDULER_RECORDS_ABSENT"
    assert analysis["cpu_alignment_audit"]["thread_cpu_exceeds_work_wall_rows"] == 2_151
    assert analysis["cpu_alignment_audit"]["thread_cpu_exceeds_trace_wall_rows"] == 1_167
    assert analysis["original_manifest_audit"] == {"artifact_count": 340, "mismatches": 0}
    assert len(rows) == 2_560
    assert all(int(row["submit_start_ns"]) <= int(row["mapped_api_start_lower_ns"]) for row in rows)
    assert all(int(row["mapped_api_start_upper_ns"]) <= int(row["submit_end_ns"]) for row in rows)
    assert all(int(row["mapped_kernel_start_lower_ns"]) <= int(row["mapped_kernel_start_upper_ns"]) for row in rows)
    assert all(int(row["mapped_kernel_end_lower_ns"]) <= int(row["mapped_kernel_end_upper_ns"]) for row in rows)


def main() -> int:
    test_terminal_cpu_sample_is_not_aligned_to_work_or_trace_wall()
    test_common_offset_bounds_intersect_every_launch_bracket()
    test_mapped_kernel_envelope_uses_both_offset_endpoints()
    test_response_p99_uses_documented_lower_order_statistic()
    test_generated_correction_is_independently_auditable()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
