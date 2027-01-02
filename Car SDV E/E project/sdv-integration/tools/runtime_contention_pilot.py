#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_pilot.py RUNTIME_BASELINE GPU_LOAD OUTPUT_DIR

from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from collections.abc import Mapping
from typing import Final, TextIO, TypedDict

from runtime_contention_analysis import ConditionAnalysis, analyze_condition

CONDITIONS: Final = ("cpu-only", "host-control", "gpu-compute", "gpu-memory")


@dataclass(frozen=True, slots=True)
class PilotPaths:
    runtime: Path
    gpu: Path
    output: Path


@dataclass(frozen=True, slots=True)
class ProcessResult:
    command: tuple[str, ...]
    exit_code: int


class ConditionProcessResult(TypedDict):
    cpu_exit_code: int
    gpu_exit_code: int | None
    telemetry_exit_code: int


@dataclass(frozen=True, slots=True)
class GpuReadyError(Exception):
    condition: str

    def __str__(self) -> str:
        return f"GPU load did not publish its CSV header for {self.condition}"


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while chunk := source.read(1024 * 1024):
            digest.update(chunk)
    return digest.hexdigest()


def runtime_command(paths: PilotPaths, condition: str, directory: Path) -> tuple[str, ...]:
    return (
        str(paths.runtime), f"contention-{condition}", "1", "90", "120000", "1", "128",
        "edf", "on", "10000000", "8000000", "--bundle-output", str(directory / "cpu-bundle"),
        "--csv-output", str(directory / "cpu.csv"), "--seed", "42", "--trace-capacity", "500",
        "--admission-mode", "same-release-batch", "--task", "A,30,10000000,8000000,0,1,1,90000",
        "--task", "B,30,10000000,5000000,0,9,1,210000", "--task",
        "C,30,10000000,2000000,0,3,1,120000",
    )


def gpu_command(paths: PilotPaths, condition: str) -> tuple[str, ...]:
    work = {"host-control": "1", "gpu-compute": "2048", "gpu-memory": "16"}[condition]
    return (str(paths.gpu), condition, "160", "2500", "2", "16", work)


def run_cpu(command: tuple[str, ...], directory: Path) -> ProcessResult:
    with (directory / "cpu.stdout.log").open("w", encoding="utf-8") as stdout, \
         (directory / "cpu.stderr.log").open("w", encoding="utf-8") as stderr:
        completed = subprocess.run(command, stdout=stdout, stderr=stderr, check=False)
    return ProcessResult(command, completed.returncode)


def start_telemetry(directory: Path) -> tuple[subprocess.Popen[str], TextIO]:
    output = (directory / "tegrastats.log").open("w", encoding="utf-8")
    process = subprocess.Popen(
        ("/usr/bin/tegrastats", "--interval", "50"),
        stdout=output,
        stderr=subprocess.STDOUT,
        text=True,
    )
    return process, output


def stop_telemetry(process: subprocess.Popen[str], output: TextIO) -> int:
    process.terminate()
    try:
        exit_code = process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        exit_code = process.wait(timeout=5)
    output.close()
    return exit_code


def run_condition(paths: PilotPaths, condition: str) -> tuple[ProcessResult, ProcessResult | None, int]:
    directory = paths.output / condition
    directory.mkdir()
    telemetry, telemetry_output = start_telemetry(directory)
    gpu_process: subprocess.Popen[str] | None = None
    gpu_result: ProcessResult | None = None
    try:
        if condition != "cpu-only":
            command = gpu_command(paths, condition)
            gpu_process = subprocess.Popen(
                command,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            if gpu_process.stdout is None or gpu_process.stdout.readline() == "":
                raise GpuReadyError(condition)
        cpu_result = run_cpu(runtime_command(paths, condition, directory), directory)
        if gpu_process is not None:
            stdout, stderr = gpu_process.communicate(timeout=30)
            header = "condition,sequence,scheduled_ns,release_ns,submit_start_ns,submit_end_ns,sync_start_ns,sync_end_ns,device_event_elapsed_ns,kernel_event_ns,status,period_ns,in_flight,data_bytes,access_pattern,work_parameter\n"
            (directory / "gpu.csv").write_text(header + stdout, encoding="utf-8")
            (directory / "gpu.stderr.log").write_text(stderr, encoding="utf-8")
            gpu_result = ProcessResult(gpu_command(paths, condition), gpu_process.returncode)
    finally:
        telemetry_exit = stop_telemetry(telemetry, telemetry_output)
    return cpu_result, gpu_result, telemetry_exit


def read_command(command: tuple[str, ...]) -> tuple[int, str]:
    completed = subprocess.run(command, capture_output=True, text=True, check=False)
    return completed.returncode, completed.stdout + completed.stderr


def write_json[Value](path: Path, value: Value) -> None:
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def pilot_gate_errors(
    condition_results: Mapping[str, ConditionProcessResult],
    analyses: Mapping[str, ConditionAnalysis],
) -> list[str]:
    errors: list[str] = []
    for condition in CONDITIONS:
        result = condition_results.get(condition)
        analysis = analyses.get(condition)
        if result is None:
            errors.append(f"{condition}: missing process result")
            continue
        if analysis is None:
            errors.append(f"{condition}: missing analysis")
            continue
        if result["cpu_exit_code"] != 0:
            errors.append(f"{condition}: CPU exit {result['cpu_exit_code']}")
        expected_gpu_exit = None if condition == "cpu-only" else 0
        if result["gpu_exit_code"] != expected_gpu_exit:
            errors.append(f"{condition}: GPU exit {result['gpu_exit_code']}, expected {expected_gpu_exit}")
        if result["telemetry_exit_code"] != -15:
            errors.append(f"{condition}: telemetry exit {result['telemetry_exit_code']}, expected -15")
        errors.extend(f"{condition}: {error}" for error in analysis["validation"]["errors"])
    return errors


def main() -> int:
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} RUNTIME_BASELINE GPU_LOAD OUTPUT_DIR", file=sys.stderr)
        return 64
    paths = PilotPaths(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve())
    if paths.output.exists():
        print("output directory already exists", file=sys.stderr)
        return 64
    paths.output.mkdir(parents=True)
    start_time = utc_now()
    nvpmodel_pre = read_command(("/usr/sbin/nvpmodel", "-q"))
    condition_results: dict[str, ConditionProcessResult] = {}
    analyses: dict[str, ConditionAnalysis] = {}
    for condition in CONDITIONS:
        cpu, gpu, telemetry_exit = run_condition(paths, condition)
        condition_results[condition] = {
            "cpu_exit_code": cpu.exit_code,
            "gpu_exit_code": None if gpu is None else gpu.exit_code,
            "telemetry_exit_code": telemetry_exit,
        }
        directory = paths.output / condition
        analyses[condition] = analyze_condition(directory, condition)
        write_json(directory / "analysis.json", analyses[condition])
        write_json(directory / "commands.json", {
            "runtime": list(cpu.command),
            "gpu": None if gpu is None else list(gpu.command),
        })
    nvpmodel_post = read_command(("/usr/sbin/nvpmodel", "-q"))
    write_json(paths.output / "analysis.json", analyses)
    config = {
        "conditions_in_serial_order": list(CONDITIONS),
        "cpu": {
            "admission_mode": "same-release-batch", "jobs": 90, "policy": "edf",
            "queue_capacity": 128, "repetitions": 1, "seed": 42, "trace_capacity": 500,
            "workers": 1, "task_graph": [
                "A,30,10000000,8000000,0,1,1,90000",
                "B,30,10000000,5000000,0,9,1,210000",
                "C,30,10000000,2000000,0,3,1,120000",
            ],
        },
        "gpu": {
            "operations": 160, "period_us": 2500, "in_flight": 2, "data_mib": 16,
            "host_control_work": 1, "compute_iterations": 2048, "memory_passes": 16,
        },
        "telemetry": {"tool": "/usr/bin/tegrastats", "interval_ms": 50},
    }
    write_json(paths.output / "config.json", config)
    gate_errors = pilot_gate_errors(condition_results, analyses)
    artifacts = {
        str(path.relative_to(paths.output)): sha256(path)
        for path in sorted(paths.output.rglob("*"))
        if path.is_file() and path.name != "manifest.json"
    }
    manifest = {
        "schema_version": 1,
        "run_id": paths.output.name,
        "status": "FAIL" if gate_errors else "PASS_VALIDITY",
        "evidence_class": "MEASURED_SYNTHETIC_CPU_GPU_CONTENTION",
        "validation_errors": gate_errors,
        "device_execution_overlap": "UNPROVEN",
        "telemetry_condition_comparison_valid": False,
        "start_time_utc": start_time,
        "end_time_utc": utc_now(),
        "source_commit": read_command(("git", "rev-parse", "HEAD"))[1].strip(),
        "source_dirty": bool(read_command(("git", "status", "--short"))[1].strip()),
        "condition_results": condition_results,
        "nvpmodel_pre": {"exit_code": nvpmodel_pre[0], "output": nvpmodel_pre[1]},
        "nvpmodel_post": {"exit_code": nvpmodel_post[0], "output": nvpmodel_post[1]},
        "artifacts_sha256": artifacts,
        "limitations": [
            "One serial pilot per condition; descriptive only and not a causal or ranking result",
            "tegrastats is sampled external telemetry; it does not attribute utilization to a process",
            "CUDA event durations and CLOCK_MONOTONIC host timestamps are separate clock domains",
            "Host submit-to-slot-sync intersections do not prove concurrent device execution",
            "tegrastats samples lack monotonic timestamps and are not condition-comparable",
            "TensorRT headers and trtexec are unavailable, so synthetic CUDA kernels are used",
            "Power and clock settings are observed but not changed or fixed by this harness",
        ],
    }
    write_json(paths.output / "manifest.json", manifest)
    return 1 if gate_errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
