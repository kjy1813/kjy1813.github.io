#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_campaign.py RUNTIME_BASELINE GPU_LOAD CAMPAIGN_DIR

from __future__ import annotations

import hashlib
import json
import os
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Final, TypedDict

from runtime_contention_analysis import ConditionAnalysis, analyze_condition
from runtime_contention_campaign_core import CampaignRun, campaign_runs
from runtime_contention_contract import ExpectedCondition

GPU_HEADER: Final = "condition,sequence,scheduled_ns,release_ns,submit_start_ns,submit_end_ns,sync_start_ns,sync_end_ns,device_event_elapsed_ns,kernel_event_ns,status,period_ns,in_flight,data_bytes,access_pattern,work_parameter\n"


@dataclass(frozen=True, slots=True)
class CampaignPaths:
    runtime: Path
    gpu: Path
    root: Path
    telemetry: Path


@dataclass(frozen=True, slots=True)
class CampaignProtocol:
    gpu_period_us: int

    @property
    def gpu_period_ns(self) -> int:
        return self.gpu_period_us * 1_000

    @property
    def expected_gpu_rate_hz(self) -> float:
        return 1_000_000.0 / self.gpu_period_us


@dataclass(frozen=True, slots=True)
class GpuReadyError(Exception):
    run_name: str

    def __str__(self) -> str:
        return f"GPU header unavailable for {self.run_name}"


class RunRecord(TypedDict):
    block: int
    position: int
    condition: str
    directory: str
    cpu_exit_code: int
    gpu_exit_code: int | None
    telemetry_exit_code: int
    validity_errors: list[str]


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while chunk := source.read(1024 * 1024):
            digest.update(chunk)
    return digest.hexdigest()


def write_json[Value](path: Path, value: Value) -> None:
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def read_command(command: tuple[str, ...]) -> tuple[int, str]:
    completed = subprocess.run(command, capture_output=True, text=True, check=False)
    return completed.returncode, completed.stdout + completed.stderr


def runtime_command(paths: CampaignPaths, run: CampaignRun, directory: Path) -> tuple[str, ...]:
    return (
        str(paths.runtime), run.cpu_label, "1", "90", "120000", "1", "128", "edf", "on",
        "10000000", "8000000", "--bundle-output", str(directory / "cpu-bundle"),
        "--csv-output", str(directory / "cpu.csv"), "--seed", "42", "--trace-capacity", "500",
        "--admission-mode", "same-release-batch", "--task", "A,30,10000000,8000000,0,1,1,90000",
        "--task", "B,30,10000000,5000000,0,9,1,210000", "--task",
        "C,30,10000000,2000000,0,3,1,120000",
    )


def gpu_command(paths: CampaignPaths, protocol: CampaignProtocol, condition: str) -> tuple[str, ...]:
    work = {"host-control": "1", "gpu-compute": "2048", "gpu-memory": "16"}[condition]
    return (str(paths.gpu), condition, "160", str(protocol.gpu_period_us), "2", "16", work)


def run_cpu(command: tuple[str, ...], directory: Path) -> int:
    with (directory / "cpu.stdout.log").open("w", encoding="utf-8") as stdout, \
         (directory / "cpu.stderr.log").open("w", encoding="utf-8") as stderr:
        return subprocess.run(command, stdout=stdout, stderr=stderr, check=False).returncode


def run_once(paths: CampaignPaths, protocol: CampaignProtocol, run: CampaignRun) -> tuple[RunRecord, ConditionAnalysis]:
    directory = paths.root / "data" / run.directory_name
    directory.mkdir()
    telemetry_command = (sys.executable, str(paths.telemetry), str(directory / "telemetry.csv"), str(directory / "telemetry.stderr.log"))
    telemetry = subprocess.Popen(telemetry_command)
    time.sleep(0.1)
    gpu_process: subprocess.Popen[str] | None = None
    gpu_exit: int | None = None
    gpu_full_command: tuple[str, ...] | None = None
    try:
        if run.condition != "cpu-only":
            gpu_full_command = gpu_command(paths, protocol, run.condition)
            gpu_process = subprocess.Popen(gpu_full_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            if gpu_process.stdout is None or gpu_process.stdout.readline() == "":
                raise GpuReadyError(run.directory_name)
        cpu_full_command = runtime_command(paths, run, directory)
        cpu_exit = run_cpu(cpu_full_command, directory)
        if gpu_process is not None:
            stdout, stderr = gpu_process.communicate(timeout=30)
            (directory / "gpu.csv").write_text(GPU_HEADER + stdout, encoding="utf-8")
            (directory / "gpu.stderr.log").write_text(stderr, encoding="utf-8")
            gpu_exit = gpu_process.returncode
    finally:
        if gpu_process is not None and gpu_process.poll() is None:
            gpu_process.terminate()
            gpu_process.wait(timeout=5)
        telemetry.terminate()
        telemetry_exit = telemetry.wait(timeout=5)
    expected = ExpectedCondition(run.condition, run.expected_cpu_run_id, protocol.gpu_period_ns)
    analysis = analyze_condition(directory, expected)
    errors = list(analysis["validation"]["errors"])
    if cpu_exit != 0:
        errors.append(f"CPU exit {cpu_exit}")
    expected_gpu_exit = None if run.condition == "cpu-only" else 0
    if gpu_exit != expected_gpu_exit:
        errors.append(f"GPU exit {gpu_exit}, expected {expected_gpu_exit}")
    if telemetry_exit != 0:
        errors.append(f"telemetry exit {telemetry_exit}")
    telemetry_analysis = analysis["telemetry"]
    if telemetry_analysis["sample_count"] < 3:
        errors.append(f"CPU-window telemetry samples {telemetry_analysis['sample_count']} below 3")
    if telemetry_analysis["max_gap_ns"] is None or telemetry_analysis["max_gap_ns"] > 100_000_000:
        errors.append(f"telemetry max gap {telemetry_analysis['max_gap_ns']} exceeds 100000000")
    if run.condition != "cpu-only":
        achieved = analysis["gpu"]["achieved_release_rate_hz"]
        expected_rate = protocol.expected_gpu_rate_hz
        if achieved is None or abs(achieved - expected_rate) / expected_rate > 0.01:
            errors.append(f"achieved GPU release rate {achieved} outside {expected_rate} Hz +/-1%")
        if analysis["gpu"]["release_overrun_count"] != 0:
            errors.append(f"GPU release overruns {analysis['gpu']['release_overrun_count']} exceed 0")
    write_json(directory / "analysis.json", analysis)
    write_json(directory / "commands.json", {
        "cpu": list(cpu_full_command),
        "gpu": None if gpu_full_command is None else list(gpu_full_command),
        "telemetry": list(telemetry_command),
    })
    return {
        "block": run.block,
        "position": run.position,
        "condition": run.condition,
        "directory": run.directory_name,
        "cpu_exit_code": cpu_exit,
        "gpu_exit_code": gpu_exit,
        "telemetry_exit_code": telemetry_exit,
        "validity_errors": errors,
    }, analysis


def main() -> int:
    if len(sys.argv) != 5 or not sys.argv[4].isdecimal():
        print(f"Usage: {sys.argv[0]} RUNTIME_BASELINE GPU_LOAD CAMPAIGN_DIR GPU_PERIOD_US", file=sys.stderr)
        return 64
    gpu_period_us = int(sys.argv[4])
    if gpu_period_us == 0 or gpu_period_us > 1_000_000:
        print("GPU_PERIOD_US must be in [1, 1000000]", file=sys.stderr)
        return 64
    root = Path(sys.argv[3]).resolve()
    paths = CampaignPaths(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), root, Path(__file__).with_name("runtime_contention_telemetry.py"))
    protocol = CampaignProtocol(gpu_period_us)
    preregistration = root / "preregistration.json"
    if not preregistration.is_file() or (root / "data").exists() or (root / "manifest.json").exists():
        print("campaign must contain preregistration only and no prior data/manifest", file=sys.stderr)
        return 64
    (root / "data").mkdir()
    start_time = utc_now()
    nvpmodel_pre = read_command(("/usr/sbin/nvpmodel", "-q"))
    records: list[RunRecord] = []
    analyses: dict[str, ConditionAnalysis] = {}
    runs = campaign_runs()
    for index, run in enumerate(runs):
        record, analysis = run_once(paths, protocol, run)
        records.append(record)
        analyses[run.directory_name] = analysis
        if index + 1 < len(runs):
            time.sleep(1)
    nvpmodel_post = read_command(("/usr/sbin/nvpmodel", "-q"))
    write_json(root / "analysis.json", analyses)
    write_json(root / "run-records.json", records)
    artifacts = {
        str(path.relative_to(root)): sha256(path)
        for path in sorted(root.rglob("*"))
        if path.is_file() and path.name != "manifest.json"
    }
    invalid_runs = [record["directory"] for record in records if record["validity_errors"]]
    profiler_version = os.environ.get("RUNTIME_CONTENTION_PROFILER_VERSION")
    overlap_state = "PENDING_PROFILER_ANALYSIS" if profiler_version else "UNVERIFIABLE_INSTALLED_PROFILER_INCOMPATIBLE"
    manifest = {
        "schema_version": 1,
        "campaign_id": root.name,
        "status": "INVALID_CONTROL_GATES" if invalid_runs else "COMPLETE_DEVICE_OVERLAP_ANALYSIS_PENDING",
        "causal_claim_allowed": False,
        "device_execution_overlap": overlap_state,
        "profiler": {
            "version": profiler_version,
            "state": overlap_state,
            "compatible_extracted_profiler_requested": profiler_version is not None,
        },
        "gpu_period_us": protocol.gpu_period_us,
        "expected_gpu_rate_hz": protocol.expected_gpu_rate_hz,
        "start_time_utc": start_time,
        "end_time_utc": utc_now(),
        "run_count": len(records),
        "invalid_run_count": len(invalid_runs),
        "invalid_runs": invalid_runs,
        "nvpmodel_pre": {"exit_code": nvpmodel_pre[0], "output": nvpmodel_pre[1]},
        "nvpmodel_post": {"exit_code": nvpmodel_post[0], "output": nvpmodel_post[1]},
        "source_commit": read_command(("git", "rev-parse", "HEAD"))[1].strip(),
        "source_dirty": bool(read_command(("git", "status", "--short"))[1].strip()),
        "artifacts_sha256": artifacts,
    }
    write_json(root / "manifest.json", manifest)
    return 1 if invalid_runs else 0


if __name__ == "__main__":
    raise SystemExit(main())
