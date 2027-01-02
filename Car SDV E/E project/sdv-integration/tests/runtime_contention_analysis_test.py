#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_analysis_test.py

from __future__ import annotations

import csv
import sys
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from runtime_contention_analysis import ConditionAnalysis, analyze_condition  # noqa: E402
from runtime_contention_pilot import ConditionProcessResult, pilot_gate_errors  # noqa: E402

CPU_FIELDS = (
    "run_id", "task_id", "sequence", "release_ns", "actual_release_ns",
    "enqueue_ns", "dequeue_ns", "worker_start_ns", "deadline_ns",
    "result_delivery_ns", "terminal_ns", "terminal_status",
)
GPU_FIELDS = (
    "condition", "sequence", "scheduled_ns", "release_ns", "submit_start_ns",
    "submit_end_ns", "sync_start_ns", "sync_end_ns", "device_event_elapsed_ns",
    "kernel_event_ns", "status", "period_ns", "in_flight", "data_bytes",
    "access_pattern", "work_parameter",
)


def write_csv(path: Path, fields: tuple[str, ...], rows: list[tuple[str, ...]]) -> None:
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(fields)
        writer.writerows(rows)


def cpu_rows(condition: str, status: str = "COMPLETED_ON_TIME") -> list[tuple[str, ...]]:
    rows: list[tuple[str, ...]] = []
    for task_id in ("A", "B", "C"):
        for sequence in range(30):
            release = 1_000_000_000 + sequence * 10_000_000
            rows.append((
                f"contention-{condition}-r1", task_id, str(sequence), str(release),
                str(release + 100), str(release + 200), str(release + 300),
                str(release + 400), str(release + 8_000_000), str(release + 1_000_000),
                str(release + 1_000_100), status,
            ))
    return rows


def gpu_rows(condition: str, release_step_ns: int = 2_500_000) -> list[tuple[str, ...]]:
    work, pattern = {
        "host-control": ("1", "none"),
        "gpu-compute": ("2048", "one-element-per-thread-register-heavy"),
        "gpu-memory": ("16", "grid-stride-contiguous-read-write"),
    }[condition]
    rows: list[tuple[str, ...]] = []
    origin = 1_000_000_000
    for sequence in range(160):
        scheduled = origin + sequence * 2_500_000
        release = origin + sequence * release_step_ns
        kernel = "" if condition == "host-control" else "700000"
        rows.append((
            condition, str(sequence), str(scheduled), str(release), str(release + 100),
            str(release + 200), str(release + 300), str(release + 900_000), "800000",
            kernel, "COMPLETE", "2500000", "2", "16777216", pattern, work,
        ))
    return rows


def write_condition(root: Path, condition: str, gpu: list[tuple[str, ...]] | None = None) -> Path:
    directory = root / condition
    directory.mkdir()
    write_csv(directory / "cpu.csv", CPU_FIELDS, cpu_rows(condition))
    if gpu is not None:
        write_csv(directory / "gpu.csv", GPU_FIELDS, gpu)
    (directory / "tegrastats.log").write_text(
        "RAM 100/1000MB CPU [10%@729] GR3D_FREQ 40% cpu@45.5C\n",
        encoding="utf-8",
    )
    return directory


def test_validity_requires_exact_identities_statuses_and_gpu_rows(root: Path) -> None:
    directory = write_condition(root, "gpu-compute", gpu_rows("gpu-compute"))

    result = analyze_condition(directory, "gpu-compute")

    assert result["validation"]["ok"] is True
    assert result["validation"]["errors"] == []
    assert result["cpu"]["conservation_ok"] is True
    assert result["gpu"]["conservation_ok"] is True


def test_paired_condition_with_empty_gpu_rows_is_invalid(root: Path) -> None:
    directory = write_condition(root, "gpu-compute")

    result = analyze_condition(directory, "gpu-compute")

    assert result["validation"]["ok"] is False
    assert result["gpu"]["conservation_ok"] is False
    assert "expected 160 GPU operations, observed 0" in result["validation"]["errors"]


def test_unknown_cpu_status_is_not_conserved(root: Path) -> None:
    directory = write_condition(root, "cpu-only")
    rows = cpu_rows("cpu-only")
    rows[0] = (*rows[0][:-1], "SOMETHING_HAPPENED")
    write_csv(directory / "cpu.csv", CPU_FIELDS, rows)

    result = analyze_condition(directory, "cpu-only")

    assert result["cpu"]["conservation_ok"] is False
    assert "unknown CPU terminal status SOMETHING_HAPPENED" in result["validation"]["errors"]


def test_gpu_error_status_is_not_conserved(root: Path) -> None:
    rows = gpu_rows("gpu-compute")
    rows[0] = (*rows[0][:10], "CUDA_ERROR", *rows[0][11:])
    directory = write_condition(root, "gpu-compute", rows)

    result = analyze_condition(directory, "gpu-compute")

    assert result["gpu"]["conservation_ok"] is False
    assert "GPU status is not COMPLETE for every operation" in result["validation"]["errors"]


def test_gpu_configuration_mismatch_is_invalid(root: Path) -> None:
    rows = gpu_rows("gpu-memory")
    rows[0] = (*rows[0][:11], "5000000", *rows[0][12:])
    directory = write_condition(root, "gpu-memory", rows)

    result = analyze_condition(directory, "gpu-memory")

    assert result["validation"]["ok"] is False
    assert "GPU row configuration does not match the declared condition" in result["validation"]["errors"]


def test_gpu_cadence_reports_achieved_rate_lateness_and_overrun(root: Path) -> None:
    directory = write_condition(root, "gpu-memory", gpu_rows("gpu-memory", 3_333_333))

    result = analyze_condition(directory, "gpu-memory")

    assert 299.9 < result["gpu"]["achieved_release_rate_hz"] < 300.1
    assert result["gpu"]["release_lateness_ns"]["sum"] == 10_599_995_760
    assert result["gpu"]["release_overrun_count"] == 156


def test_host_intersection_does_not_claim_device_overlap(root: Path) -> None:
    directory = write_condition(root, "gpu-compute", gpu_rows("gpu-compute"))

    result = analyze_condition(directory, "gpu-compute")

    assert result["host_timeline"]["slot_lifetime_intersection_observed"] is True
    assert result["host_timeline"]["device_execution_overlap"] == "UNPROVEN"
    assert "overlap" not in result


def test_telemetry_is_not_condition_comparable_without_monotonic_samples(root: Path) -> None:
    directory = write_condition(root, "cpu-only")

    result = analyze_condition(directory, "cpu-only")

    assert result["telemetry"]["condition_comparison_valid"] is False
    assert result["telemetry"]["scope"] == "UNALIGNED_FULL_COLLECTOR_LIFETIME"


def valid_pilot(root: Path) -> tuple[dict[str, ConditionProcessResult], dict[str, ConditionAnalysis]]:
    analyses: dict[str, ConditionAnalysis] = {}
    for condition in ("cpu-only", "host-control", "gpu-compute", "gpu-memory"):
        gpu = None if condition == "cpu-only" else gpu_rows(condition)
        directory = write_condition(root, condition, gpu)
        analyses[condition] = analyze_condition(directory, condition)
    results = {
        condition: {"cpu_exit_code": 0, "gpu_exit_code": None if condition == "cpu-only" else 0, "telemetry_exit_code": -15}
        for condition in analyses
    }
    return results, analyses


def test_pilot_gate_accepts_strictly_valid_evidence_without_overlap_claim(root: Path) -> None:
    results, analyses = valid_pilot(root)

    errors = pilot_gate_errors(results, analyses)

    assert errors == []


def test_pilot_gate_rejects_analysis_validation_errors(root: Path) -> None:
    results, analyses = valid_pilot(root)
    invalid_directory = root / "gpu-compute"
    (invalid_directory / "gpu.csv").unlink()
    analyses["gpu-compute"] = analyze_condition(invalid_directory, "gpu-compute")

    errors = pilot_gate_errors(results, analyses)

    assert "gpu-compute: expected 160 GPU operations, observed 0" in errors


def test_pilot_gate_rejects_process_status_errors(root: Path) -> None:
    results, analyses = valid_pilot(root)
    results["gpu-memory"]["gpu_exit_code"] = 1

    errors = pilot_gate_errors(results, analyses)

    assert "gpu-memory: GPU exit 1, expected 0" in errors


def main() -> int:
    tests = (
        test_validity_requires_exact_identities_statuses_and_gpu_rows,
        test_paired_condition_with_empty_gpu_rows_is_invalid,
        test_unknown_cpu_status_is_not_conserved,
        test_gpu_error_status_is_not_conserved,
        test_gpu_configuration_mismatch_is_invalid,
        test_gpu_cadence_reports_achieved_rate_lateness_and_overrun,
        test_host_intersection_does_not_claim_device_overlap,
        test_telemetry_is_not_condition_comparable_without_monotonic_samples,
        test_pilot_gate_accepts_strictly_valid_evidence_without_overlap_claim,
        test_pilot_gate_rejects_analysis_validation_errors,
        test_pilot_gate_rejects_process_status_errors,
    )
    for test in tests:
        with tempfile.TemporaryDirectory(prefix="runtime-contention-analysis-") as temporary:
            test(Path(temporary))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
