from __future__ import annotations

import csv
from dataclasses import dataclass
from pathlib import Path
from typing import Final, NewType, TypedDict

Nanoseconds = NewType("Nanoseconds", int)

CPU_TASKS: Final = ("A", "B", "C")
CPU_SEQUENCES: Final = range(30)
GPU_SEQUENCES: Final = range(160)
CPU_STATUSES: Final = frozenset({
    "COMPLETED_ON_TIME",
    "LATE",
    "DROPPED_QUEUE_FULL",
    "DROPPED_HANDLER_FAILED",
    "DROPPED",
    "EXPIRED_BEFORE_WORK",
    "EXPIRED_AFTER_WORK",
    "UNFINISHED_AFTER_DRAIN",
})
GPU_CONFIGS: Final = {
    "host-control": ("none", 1),
    "gpu-compute": ("one-element-per-thread-register-heavy", 2048),
    "gpu-memory": ("grid-stride-contiguous-read-write", 16),
    "cpu-only": ("", 0),
}


class ValidationAnalysis(TypedDict):
    ok: bool
    errors: list[str]


@dataclass(frozen=True, slots=True)
class ExpectedCondition:
    condition: str
    cpu_run_id: str
    gpu_period_ns: int


@dataclass(frozen=True, slots=True)
class CpuRow:
    run_id: str
    task_id: str
    sequence: int
    release_ns: Nanoseconds
    actual_release_ns: Nanoseconds
    enqueue_ns: Nanoseconds | None
    dequeue_ns: Nanoseconds | None
    worker_start_ns: Nanoseconds | None
    deadline_ns: Nanoseconds
    result_delivery_ns: Nanoseconds | None
    terminal_ns: Nanoseconds
    terminal_status: str
    telemetry_status: str


@dataclass(frozen=True, slots=True)
class GpuRow:
    condition: str
    sequence: int
    scheduled_ns: Nanoseconds
    release_ns: Nanoseconds
    submit_start_ns: Nanoseconds
    submit_end_ns: Nanoseconds
    sync_start_ns: Nanoseconds
    sync_end_ns: Nanoseconds
    device_event_elapsed_ns: Nanoseconds
    kernel_event_ns: Nanoseconds | None
    status: str
    period_ns: Nanoseconds
    in_flight: int
    data_bytes: int
    access_pattern: str
    work_parameter: int


def optional_ns(value: str | None) -> Nanoseconds | None:
    return None if value is None or value == "" else Nanoseconds(int(value))


def read_cpu_rows(path: Path) -> list[CpuRow]:
    with path.open(encoding="utf-8", newline="") as source:
        return [
            CpuRow(
                run_id=row["run_id"],
                task_id=row["task_id"],
                sequence=int(row["sequence"]),
                release_ns=Nanoseconds(int(row["release_ns"])),
                actual_release_ns=Nanoseconds(int(row["actual_release_ns"])),
                enqueue_ns=optional_ns(row.get("enqueue_ns")),
                dequeue_ns=optional_ns(row.get("dequeue_ns")),
                worker_start_ns=optional_ns(row.get("worker_start_ns")),
                deadline_ns=Nanoseconds(int(row["deadline_ns"])),
                result_delivery_ns=optional_ns(row.get("result_delivery_ns")),
                terminal_ns=Nanoseconds(int(row["terminal_ns"])),
                terminal_status=row["terminal_status"],
                telemetry_status=row.get("telemetry_status", "COMPLETE"),
            )
            for row in csv.DictReader(source)
        ]


def read_gpu_rows(path: Path) -> list[GpuRow]:
    if not path.exists():
        return []
    with path.open(encoding="utf-8", newline="") as source:
        return [
            GpuRow(
                condition=row["condition"],
                sequence=int(row["sequence"]),
                scheduled_ns=Nanoseconds(int(row["scheduled_ns"])),
                release_ns=Nanoseconds(int(row["release_ns"])),
                submit_start_ns=Nanoseconds(int(row["submit_start_ns"])),
                submit_end_ns=Nanoseconds(int(row["submit_end_ns"])),
                sync_start_ns=Nanoseconds(int(row["sync_start_ns"])),
                sync_end_ns=Nanoseconds(int(row["sync_end_ns"])),
                device_event_elapsed_ns=Nanoseconds(int(row["device_event_elapsed_ns"])),
                kernel_event_ns=optional_ns(row.get("kernel_event_ns")),
                status=row["status"],
                period_ns=Nanoseconds(int(row["period_ns"])),
                in_flight=int(row["in_flight"]),
                data_bytes=int(row["data_bytes"]),
                access_pattern=row["access_pattern"],
                work_parameter=int(row["work_parameter"]),
            )
            for row in csv.DictReader(source)
        ]


def expected_gpu_config(condition: str) -> tuple[str, int]:
    return GPU_CONFIGS.get(condition, ("INVALID", -1))


def default_expected(condition: str) -> ExpectedCondition:
    return ExpectedCondition(condition, f"contention-{condition}-r1", 2_500_000)


def validate_cpu(rows: list[CpuRow], expected: ExpectedCondition) -> list[str]:
    errors: list[str] = []
    expected_identities = {(task_id, sequence) for task_id in CPU_TASKS for sequence in CPU_SEQUENCES}
    identities = [(row.task_id, row.sequence) for row in rows]
    if len(rows) != len(expected_identities):
        errors.append(f"expected 90 CPU jobs, observed {len(rows)}")
    if set(identities) != expected_identities or len(identities) != len(set(identities)):
        errors.append("CPU identities do not exactly match A/B/C sequences 0..29")
    if any(row.run_id != expected.cpu_run_id for row in rows):
        errors.append(f"CPU run_id does not exactly match {expected.cpu_run_id}")
    for status in sorted({row.terminal_status for row in rows} - CPU_STATUSES):
        errors.append(f"unknown CPU terminal status {status}")
    if any(row.actual_release_ns < row.release_ns for row in rows):
        errors.append("CPU actual release precedes scheduled release")
    if any(row.terminal_ns < row.actual_release_ns for row in rows):
        errors.append("CPU terminal precedes actual release")
    if any(row.telemetry_status != "COMPLETE" for row in rows):
        errors.append("CPU trace telemetry is not COMPLETE for every job")
    return errors


def validate_gpu(rows: list[GpuRow], expected: ExpectedCondition) -> list[str]:
    errors: list[str] = []
    condition = expected.condition
    if condition == "cpu-only":
        if rows:
            errors.append(f"expected 0 GPU operations, observed {len(rows)}")
        return errors
    if len(rows) != len(GPU_SEQUENCES):
        errors.append(f"expected 160 GPU operations, observed {len(rows)}")
    sequences = [row.sequence for row in rows]
    if sequences != list(GPU_SEQUENCES):
        errors.append("GPU sequences do not exactly match ordered range 0..159")
    if any(row.condition != condition for row in rows):
        errors.append(f"GPU condition does not exactly match {condition}")
    if any(row.status != "COMPLETE" for row in rows):
        errors.append("GPU status is not COMPLETE for every operation")
    pattern, work = expected_gpu_config(condition)
    expected_config = (Nanoseconds(expected.gpu_period_ns), 2, 16 * 1024 * 1024, pattern, work)
    if any(
        (row.period_ns, row.in_flight, row.data_bytes, row.access_pattern, row.work_parameter) != expected_config
        for row in rows
    ):
        errors.append("GPU row configuration does not match the declared condition")
    if any(row.release_ns < row.scheduled_ns for row in rows):
        errors.append("GPU release precedes scheduled release")
    if any(
        not (row.release_ns <= row.submit_start_ns <= row.submit_end_ns <= row.sync_start_ns <= row.sync_end_ns)
        for row in rows
    ):
        errors.append("GPU host timestamps are not ordered")
    if any(
        next_row.scheduled_ns - row.scheduled_ns != row.period_ns
        for row, next_row in zip(rows, rows[1:], strict=False)
    ):
        errors.append("GPU scheduled cadence does not match period_ns")
    if condition == "host-control" and any(row.kernel_event_ns is not None for row in rows):
        errors.append("host-control unexpectedly contains kernel event durations")
    if condition != "host-control" and any(row.kernel_event_ns is None for row in rows):
        errors.append(f"{condition} is missing kernel event durations")
    return errors


def validate_condition(cpu_rows: list[CpuRow], gpu_rows: list[GpuRow], expected: ExpectedCondition) -> ValidationAnalysis:
    errors = validate_cpu(cpu_rows, expected) + validate_gpu(gpu_rows, expected)
    return {"ok": not errors, "errors": errors}
