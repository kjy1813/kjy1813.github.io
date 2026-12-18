#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_campaign_test.py

from __future__ import annotations

import csv
import sys
import tempfile
from collections import Counter
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from runtime_contention_analysis import analyze_condition  # noqa: E402
from runtime_contention_campaign import CampaignPaths, CampaignProtocol, gpu_command  # noqa: E402
from runtime_contention_campaign_core import campaign_runs  # noqa: E402
from runtime_contention_contract import ExpectedCondition  # noqa: E402
from runtime_contention_analysis_test import CPU_FIELDS, GPU_FIELDS, cpu_rows, gpu_rows, write_csv  # noqa: E402


def test_campaign_schedule_is_balanced_and_unique() -> None:
    runs = campaign_runs()

    assert len(runs) == 32
    assert len({run.directory_name for run in runs}) == 32
    assert set(Counter((run.condition, run.position) for run in runs).values()) == {2}
    assert runs[0].expected_cpu_run_id == "contention-cpu-only-b01-r1"


def test_campaign_uses_preregistered_gpu_cadence(root: Path) -> None:
    paths = CampaignPaths(root / "runtime", root / "gpu", root, root / "telemetry.py")
    protocol = CampaignProtocol(gpu_period_us=20_000)

    command = gpu_command(paths, protocol, "gpu-memory")

    assert command[3] == "20000"
    assert protocol.gpu_period_ns == 20_000_000
    assert protocol.expected_gpu_rate_hz == 50.0


def test_campaign_expected_period_and_run_identity_are_strict(root: Path) -> None:
    directory = root / "gpu-memory"
    directory.mkdir()
    rows = cpu_rows("gpu-memory")
    rows = [("contention-gpu-memory-b01-r1", *row[1:]) for row in rows]
    gpu = gpu_rows("gpu-memory", 4_000_000)
    gpu = [
        (*row[:2], str(1_000_000_000 + sequence * 4_000_000), str(1_000_000_000 + sequence * 4_000_000), *row[4:11], "4000000", *row[12:])
        for sequence, row in enumerate(gpu)
    ]
    write_csv(directory / "cpu.csv", CPU_FIELDS, rows)
    write_csv(directory / "gpu.csv", GPU_FIELDS, gpu)
    (directory / "tegrastats.log").write_text("", encoding="utf-8")
    expected = ExpectedCondition("gpu-memory", "contention-gpu-memory-b01-r1", 4_000_000)

    result = analyze_condition(directory, expected)

    assert result["validation"]["ok"] is True


def test_monotonic_telemetry_is_clipped_to_cpu_window(root: Path) -> None:
    directory = root / "cpu-only"
    directory.mkdir()
    rows = cpu_rows("cpu-only")
    rows = [("contention-cpu-only-b01-r1", *row[1:]) for row in rows]
    write_csv(directory / "cpu.csv", CPU_FIELDS, rows)
    with (directory / "telemetry.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(("capture_monotonic_ns", "raw_line"))
        for timestamp, utilization in ((999_000_000, 1), (1_000_000_100, 10), (1_050_000_000, 20), (1_100_000_000, 30), (1_400_000_000, 99)):
            writer.writerow((timestamp, f"CPU [{utilization}%@729] GR3D_FREQ {utilization}% cpu@45.0C"))
    expected = ExpectedCondition("cpu-only", "contention-cpu-only-b01-r1", 4_000_000)

    result = analyze_condition(directory, expected)

    assert result["telemetry"]["total_sample_count"] == 5
    assert result["telemetry"]["sample_count"] == 3
    assert result["telemetry"]["cpu_util_percent"]["max"] == 30
    assert result["telemetry"]["alignment_status"] == "HOST_RECEIPT_MONOTONIC_CPU_WINDOW"
    assert result["telemetry"]["max_gap_ns"] == 50_000_000


def main() -> int:
    test_campaign_schedule_is_balanced_and_unique()
    for test in (
        test_campaign_uses_preregistered_gpu_cadence,
        test_campaign_expected_period_and_run_identity_are_strict,
        test_monotonic_telemetry_is_clipped_to_cpu_window,
    ):
        with tempfile.TemporaryDirectory(prefix="runtime-contention-campaign-") as temporary:
            test(Path(temporary))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
