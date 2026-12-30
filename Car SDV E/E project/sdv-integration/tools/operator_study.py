#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

from __future__ import annotations

import argparse
import fcntl
import hashlib
import json
import os
import resource
import signal
import subprocess
import sys
import time
from contextlib import contextmanager
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Iterator, Final

from operator_study_support import append_journal, bundle_affinity, bundle_invocation_and_config, child_affinity, fsync_directory, observe_host, private_regular, validate_metrics

LOCK_ROOT_NAME: Final = "sw03-study-locks"
ALLOWED_ENV_KEYS: Final = frozenset({"PATH", "PYTHONPATH", "HOME", "LANG", "LC_ALL", "TZ"})
DENOMINATOR_KEYS: Final = frozenset({"deadline_miss_rate", "drop_rate", "completion_rate", "latency", "freshness_violation_rate", "freshness_known_coverage"})
MAX_RUNTIME_INTERVAL_NS: Final = 3_600_000_000_000
ALLOWED_POLICY_ARGS: Final = frozenset({
    "fifo", "static-priority", "edf", "fixed-guard", "fixed-guard-no-wait",
    "release-edf", "cost-slack", "pcas", "pcas-no-counterfactual",
    "pcas-no-risk-gate", "pcas-no-alternative", "pcas-no-wait",
})


@dataclass(frozen=True, slots=True)
class RunSpec:
    run_id: str
    policy_arg: str
    argv: tuple[str, ...]
    bundle_root: Path


@dataclass(frozen=True, slots=True)
class StudySpec:
    binary: Path
    binary_sha256: str
    affinity: tuple[int, ...]
    environment: dict[str, str]
    runs: tuple[RunSpec, ...]
    operator_trust: str
    timeout_seconds: float
    cwd: Path
    preregistration: Path
    preregistration_sha256: str
    governor: str
    policy_order: tuple[str, str]
    study_spec: dict[str, object]


def sha256_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while chunk := source.read(1024 * 1024):
            digest.update(chunk)
    return digest.hexdigest()


def required_string(value: object, name: str) -> str:
    if not isinstance(value, str) or not value:
        raise ValueError(f"{name} must be a non-empty string")
    return value


def parse_manifest(raw: bytes) -> StudySpec:
    value = json.loads(raw.decode("utf-8"))
    if not isinstance(value, dict) or value.get("schema_version") != 1 or value.get("mode") != "operator-controlled":
        raise ValueError("manifest must use schema_version 1 and operator-controlled mode")
    binary_input = Path(required_string(value.get("binary"), "binary"))
    if binary_input.is_symlink():
        raise ValueError("binary must not be a symlink")
    binary = binary_input.resolve(strict=True)
    binary_sha256 = required_string(value.get("binary_sha256"), "binary_sha256").lower()
    if len(binary_sha256) != 64 or any(character not in "0123456789abcdef" for character in binary_sha256):
        raise ValueError("binary_sha256 must be a lowercase SHA-256 digest")
    affinity_value = value.get("affinity")
    if not isinstance(affinity_value, list) or not affinity_value or not all(isinstance(cpu, int) and cpu >= 0 for cpu in affinity_value):
        raise ValueError("affinity must be a non-empty list of non-negative CPU numbers")
    environment_value = value.get("environment")
    if not isinstance(environment_value, dict) or not all(isinstance(key, str) and isinstance(item, str) for key, item in environment_value.items()):
        raise ValueError("environment must be a string-to-string mapping")
    if set(environment_value) - ALLOWED_ENV_KEYS:
        raise ValueError("environment contains a non-allowlisted key")
    cwd_input = Path(required_string(value.get("cwd"), "cwd"))
    if cwd_input.is_symlink() or not cwd_input.is_dir():
        raise ValueError("cwd must be an existing non-symlink directory")
    preregistration = Path(required_string(value.get("preregistration_path"), "preregistration_path"))
    preregistration_sha256 = required_string(value.get("preregistration_sha256"), "preregistration_sha256").lower()
    if len(preregistration_sha256) != 64 or any(character not in "0123456789abcdef" for character in preregistration_sha256):
        raise ValueError("preregistration_sha256 must be a lowercase SHA-256 digest")
    governor = value.get("cpu_frequency_governor", "UNKNOWN")
    if not isinstance(governor, str) or not governor:
        raise ValueError("cpu_frequency_governor must be a non-empty string")
    comparison = value.get("comparison")
    if not isinstance(comparison, dict) or not isinstance(comparison.get("block_id"), str):
        raise ValueError("comparison must explicitly specify block_id")
    policies = comparison.get("policies")
    paired_rows = comparison.get("paired_rows")
    if not isinstance(policies, list) or len(policies) != 2 or not all(isinstance(policy, dict) and isinstance(policy.get("policy_arg"), str) for policy in policies):
        raise ValueError("comparison must explicitly specify exactly two policies")
    policy_order = tuple(policy["policy_arg"] for policy in policies)
    policy_args = set(policy_order)
    if not policy_args <= ALLOWED_POLICY_ARGS:
        raise ValueError("comparison contains an unsupported policy intervention")
    timeout = value.get("timeout_seconds", 60.0)
    if not isinstance(timeout, (int, float)) or timeout <= 0:
        raise ValueError("timeout_seconds must be positive")
    canonical_controls = comparison.get("controls")
    denominators = comparison.get("denominators")
    if len(policy_args) != 2 or not isinstance(paired_rows, list) or len(paired_rows) < 5:
        raise ValueError("comparison must explicitly specify at least five paired rows")
    if not isinstance(canonical_controls, dict) or set(canonical_controls) != {"seed", "workload", "affinity", "environment", "budget", "freshness"}:
        raise ValueError("comparison must declare canonical controls")
    if canonical_controls.get("affinity") != affinity_value or canonical_controls.get("environment") != environment_value or canonical_controls.get("budget") != {"timeout_seconds": timeout}:
        raise ValueError("comparison controls must match top-level controls")
    if not isinstance(denominators, dict) or set(denominators) != DENOMINATOR_KEYS or not all(isinstance(item, str) and item for item in denominators.values()):
        raise ValueError("comparison must declare six non-empty denominator definitions")
    workload = canonical_controls.get("workload")
    if not isinstance(workload, dict) or set(workload) != {"repetitions", "jobs", "work_iterations", "workers", "queue_capacity", "tracing_enabled", "period_ns", "relative_deadline_ns"}:
        raise ValueError("comparison must declare complete runtime workload controls")
    pair_bindings: list[tuple[str, str]] = []
    pair_controls: list[str] = []
    for pair in paired_rows:
        if not isinstance(pair, dict):
            raise ValueError("each paired row must contain exactly two run_ids")
        arms = pair.get("arms")
        run_id_values = pair.get("run_ids")
        if run_id_values is None and isinstance(arms, list) and len(arms) == 2 and all(isinstance(arm, dict) for arm in arms):
            run_id_values = [arm.get("run_id") for arm in arms]
        if not isinstance(run_id_values, list) or len(run_id_values) != 2 or not all(isinstance(run_id, str) and run_id for run_id in run_id_values):
            raise ValueError("each paired row must contain exactly two run_ids")
        run_ids = tuple(run_id_values)
        if len(set(run_ids)) != 2:
            raise ValueError("paired row run_ids must be distinct")
        if set(pair.get("policy_args", [])) != policy_args:
            raise ValueError("paired row policy_args must match the two declared policies")
        pair_control_values = pair.get("controls", pair)
        if not isinstance(pair_control_values, dict) or any(pair_control_values.get(field) is None for field in ("seed", "workload", "affinity", "environment", "budget", "freshness")):
            raise ValueError("paired rows must declare seed, workload, affinity, environment, budget, and freshness")
        freshness = pair_control_values["freshness"]
        if not isinstance(freshness, dict) or not isinstance(freshness.get("limit_ns"), int) or freshness["limit_ns"] <= 0 or not isinstance(freshness.get("source_sample_period_ns"), int) or freshness["source_sample_period_ns"] <= 0:
            raise ValueError("freshness must declare positive limit_ns and source_sample_period_ns")
        pair_controls.append(json.dumps({field: pair_control_values[field] for field in ("seed", "workload", "affinity", "environment", "budget", "freshness")}, sort_keys=True))
        if canonical_controls != {field: pair_control_values[field] for field in ("seed", "workload", "affinity", "environment", "budget", "freshness")}:
            raise ValueError("paired row controls must match canonical controls")
        if arms is not None:
            if not isinstance(arms, list) or len(arms) != 2 or not all(isinstance(arm, dict) for arm in arms):
                raise ValueError("paired rows arms must contain exactly two objects")
            if tuple(arm.get("run_id") for arm in arms) != run_ids:
                raise ValueError("paired row arms must bind its run_ids in order")
            if tuple(arm.get("policy_arg") for arm in arms) not in (policy_order, policy_order[::-1]):
                raise ValueError("paired row arms must use a counterbalanced policy order")
            for arm in arms:
                if any(arm.get(field) != canonical_controls[field] for field in ("seed", "workload", "affinity", "environment", "budget", "freshness")):
                    raise ValueError("paired arm controls must match canonical controls")
            for field in ("seed", "workload", "affinity", "environment", "cwd", "budget", "freshness"):
                values = {json.dumps(arm.get(field), sort_keys=True) for arm in arms}
                if len(values) != 1:
                    raise ValueError(f"paired arms must have equal {field}")
        pair_bindings.append(run_ids)
    if len(set(pair_controls)) != 1:
        raise ValueError("repeated paired rows must use identical controls")
    runs_value = value.get("runs")
    if not isinstance(runs_value, list) or not runs_value:
        raise ValueError("runs must be a non-empty list")
    runs: list[RunSpec] = []
    seen_ids: set[str] = set()
    seen_bundles: set[Path] = set()
    argv_template: tuple[str, ...] | None = None
    for item in runs_value:
        if not isinstance(item, dict):
            raise ValueError("each run must be an object")
        run_id = required_string(item.get("run_id"), "run_id")
        policy_arg = required_string(item.get("policy_arg"), f"run {run_id} policy_arg")
        if policy_arg not in policy_args:
            raise ValueError(f"run {run_id} uses an undeclared policy_arg")
        argv_value = item.get("argv")
        if run_id in {".", ".."} or Path(run_id).name != run_id or not isinstance(argv_value, list) or not all(isinstance(arg, str) for arg in argv_value):
            raise ValueError(f"run {run_id} has unsafe id or argv")
        bundle_text = required_string(item.get("bundle_root"), f"run {run_id} bundle_root")
        bundle_input = Path(bundle_text)
        bundle_root = bundle_input if bundle_input.is_symlink() else bundle_input.resolve()
        marker = [index for index, arg in enumerate(argv_value) if arg == "--bundle-output"]
        if argv_value[:1] != [str(binary)] or argv_value[1:2] != [run_id] or len(argv_value) < 11 or (len(argv_value) - 11) % 2 != 0 or len(marker) != 1 or marker[0] + 1 >= len(argv_value) or argv_value[marker[0] + 1] != str(bundle_root):
            raise ValueError(f"run {run_id} argv must name binary and exact --bundle-output path")
        policy_markers = [index for index, arg in enumerate(argv_value) if arg == policy_arg]
        if policy_markers != [7]:
            raise ValueError(f"run {run_id} policy must be at argv position 7")
        positional = argv_value[2:11]
        if not all(argument.isdecimal() for argument in (*positional[:5], *positional[7:])) or argv_value[8] not in {"on", "off"}:
            raise ValueError(f"run {run_id} has malformed runtime positional controls")
        positional_values = [int(argument) for argument in (*positional[:5], *positional[7:])]
        if any(argument <= 0 for argument in positional_values) or positional_values[-1] > positional_values[-2]:
            raise ValueError(f"run {run_id} has invalid runtime positional controls")
        expected_workload = canonical_controls["workload"]
        actual_workload = dict(zip(("repetitions", "jobs", "work_iterations", "workers", "queue_capacity", "period_ns", "relative_deadline_ns"), positional_values, strict=True))
        actual_workload["tracing_enabled"] = argv_value[8] == "on"
        if actual_workload != expected_workload:
            raise ValueError(f"run {run_id} positional controls do not match canonical controls")
        optional_flags = {argv_value[index] for index in range(11, len(argv_value), 2)}
        allowed_flags = {"--csv-output", "--bundle-output", "--seed", "--trace-capacity", "--admission-mode", "--lookahead-ns", "--release-jitter-ns", "--guard-ns", "--max-defer-ns", "--result-freshness-limit-ns", "--source-sample-period-ns", "--configured-clock-offset-uncertainty-ns", "--freshness-uncertainty-limit-ns", "--task", "--pcas-budget", "--pcas-prediction-step-budget", "--pcas-stale-after-ns", "--pcas-confidence-milli"}
        if not optional_flags <= allowed_flags or sum(flag == "--seed" for flag in argv_value) != 1:
            raise ValueError(f"run {run_id} must contain exactly one --seed and only valid runtime flags")
        seed_index = argv_value.index("--seed")
        if seed_index + 1 >= len(argv_value) or not argv_value[seed_index + 1].isdecimal() or int(argv_value[seed_index + 1]) != canonical_controls["seed"]:
            raise ValueError(f"run {run_id} --seed does not match canonical controls")
        freshness_values: dict[str, int] = {}
        for flag in ("--result-freshness-limit-ns", "--source-sample-period-ns"):
            indices = [index for index, arg in enumerate(argv_value) if arg == flag]
            if len(indices) != 1 or indices[0] + 1 >= len(argv_value) or not argv_value[indices[0] + 1].isdecimal() or int(argv_value[indices[0] + 1]) <= 0:
                raise ValueError(f"run {run_id} must enable runtime freshness with {flag}")
            freshness_values[flag] = int(argv_value[indices[0] + 1])
        declared_freshness = canonical_controls["freshness"]
        if freshness_values["--result-freshness-limit-ns"] != declared_freshness["limit_ns"] or freshness_values["--source-sample-period-ns"] != declared_freshness["source_sample_period_ns"]:
            raise ValueError(f"run {run_id} runtime freshness does not match declared freshness")
        if policy_arg in {"fixed-guard", "fixed-guard-no-wait"}:
            release_options = ("--admission-mode", "--lookahead-ns", "--release-jitter-ns", "--guard-ns", "--max-defer-ns")
            release_values: dict[str, str] = {}
            for flag in release_options:
                indices = [index for index, arg in enumerate(argv_value) if arg == flag]
                if len(indices) != 1 or indices[0] + 1 >= len(argv_value):
                    raise ValueError(f"run {run_id} fixed-guard release options are incomplete")
                release_values[flag] = argv_value[indices[0] + 1]
            if release_values["--admission-mode"] != "same-release-batch" or any(not release_values[flag].isdecimal() for flag in release_options[1:]):
                raise ValueError(f"run {run_id} fixed-guard release options are malformed")
            lookahead = int(release_values["--lookahead-ns"])
            release_jitter = int(release_values["--release-jitter-ns"])
            guard = int(release_values["--guard-ns"])
            max_defer = int(release_values["--max-defer-ns"])
            if lookahead <= 0 or max_defer <= 0 or lookahead < guard:
                raise ValueError(f"run {run_id} fixed-guard release options are invalid")
            if any(interval > MAX_RUNTIME_INTERVAL_NS for interval in (lookahead, release_jitter, guard, max_defer)):
                raise ValueError(f"run {run_id} fixed-guard release options exceed runtime limit")
        normalized_argv = list(argv_value)
        normalized_argv[1] = "<run-id>"
        normalized_argv[policy_markers[0]] = "<policy>"
        normalized_argv[marker[0] + 1] = "<bundle-output>"
        current_template = tuple(normalized_argv)
        if argv_template is None:
            argv_template = current_template
        elif current_template != argv_template:
            raise ValueError("all runs must use identical argv controls except run_id, policy_arg, and bundle output")
        if run_id in seen_ids or bundle_root in seen_bundles:
            raise ValueError("run IDs and bundle paths must be unique")
        seen_ids.add(run_id); seen_bundles.add(bundle_root)
        runs.append(RunSpec(run_id, policy_arg, tuple(argv_value), bundle_root))
    run_by_id = {run.run_id: run for run in runs}
    expected_ids = {run_id for pair in pair_bindings for run_id in pair}
    if expected_ids != set(run_by_id) or len(expected_ids) != len(runs):
        raise ValueError("paired rows must bind every run exactly once")
    for index, (first_id, second_id) in enumerate(pair_bindings):
        actual_order = (run_by_id[first_id].policy_arg, run_by_id[second_id].policy_arg)
        expected_order = policy_order if index % 2 == 0 else policy_order[::-1]
        if actual_order != expected_order:
            raise ValueError("paired rows must use fixed counterbalanced policy order")
    runs = [run_by_id[run_id] for pair in pair_bindings for run_id in pair]
    flattened_ids = [run_id for pair in pair_bindings for run_id in pair]
    if argv_template is None:
        raise ValueError("runs must declare a normalized argv template")
    study_spec = {"policy_order": list(policy_order), "run_ids": flattened_ids, "controls": canonical_controls, "denominators": denominators, "argv_template": list(argv_template)}
    return StudySpec(binary, binary_sha256, tuple(affinity_value), dict(environment_value), tuple(runs), required_string(value.get("operator_trust"), "operator_trust"), float(timeout), cwd_input.resolve(), preregistration, preregistration_sha256, governor, policy_order, study_spec)


@contextmanager
def cooperative_lock(binary_sha256: str) -> Iterator[Path]:
    runtime_dir = Path(os.environ.get("XDG_RUNTIME_DIR", ""))
    if not runtime_dir.is_dir() or runtime_dir.is_symlink():
        raise RuntimeError("XDG_RUNTIME_DIR must be an existing non-symlink directory")
    private_regular(runtime_dir, directory=True)
    lock_dir = runtime_dir / LOCK_ROOT_NAME
    if lock_dir.exists() and lock_dir.is_symlink():
        raise RuntimeError("lock directory must not be a symlink")
    lock_dir.mkdir(mode=0o700, exist_ok=True); private_regular(lock_dir, directory=True)
    lock_path = lock_dir / f"{binary_sha256}.lock"
    descriptor = -1
    try:
        descriptor = os.open(lock_path, os.O_RDWR | os.O_CREAT | getattr(os, "O_NOFOLLOW", 0), 0o600)
        lock_stat = os.fstat(descriptor)
        if lock_stat.st_uid != os.geteuid() or lock_stat.st_mode & 0o077 or not stat_is_regular(lock_stat.st_mode):
            raise RuntimeError("lock file must be a private regular file owned by the current user")
        try:
            fcntl.flock(descriptor, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as error:
            raise RuntimeError(f"cooperative lock is busy: {lock_path}") from error
        yield lock_path
    finally:
        if descriptor >= 0:
            os.close(descriptor)


def stat_is_regular(mode: int) -> bool:
    return (mode & 0o170000) == 0o100000


def prepare_child(affinity: tuple[int, ...]) -> None:
    os.umask(0o077)
    os.sched_setaffinity(0, set(affinity))


def verify_inputs(raw: bytes, manifest_path: Path, spec: StudySpec) -> None:
    if manifest_path.read_bytes() != raw or not spec.binary.is_file() or spec.binary.is_symlink() or sha256_file(spec.binary) != spec.binary_sha256:
        raise RuntimeError("manifest or binary changed after freeze")
    if not spec.preregistration.is_file() or spec.preregistration.is_symlink() or sha256_file(spec.preregistration) != spec.preregistration_sha256:
        raise RuntimeError("preregistration changed or is unavailable")
    try:
        preregistration = json.loads(spec.preregistration.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise RuntimeError(f"preregistration is not valid JSON: {error}") from error
    if not isinstance(preregistration, dict) or not isinstance(preregistration.get("study_spec"), dict):
        raise RuntimeError("preregistration study_spec must bind controls, order, and run IDs")
    preregistration_spec = preregistration["study_spec"]
    if set(preregistration_spec.get("denominators", {})) != DENOMINATOR_KEYS:
        raise RuntimeError("preregistration must freeze six denominator definitions")
    if preregistration_spec != spec.study_spec:
        raise RuntimeError("preregistration study_spec must bind controls, order, and run IDs")


def run_one(spec: RunSpec, study: StudySpec, output_root: Path, journal: Path, frozen_raw: bytes) -> dict[str, object]:
    run_dir = output_root / f".{spec.run_id}.run"; run_dir.mkdir(mode=0o700)
    stdout_path, stderr_path = run_dir / "stdout.log", run_dir / "stderr.log"
    stdout_path.touch(mode=0o600); stderr_path.touch(mode=0o600); stdout_path.chmod(0o600); stderr_path.chmod(0o600)
    started_at = datetime.now(timezone.utc).isoformat(timespec="milliseconds"); started = time.monotonic()
    before_host, before_usage = observe_host(study.affinity), resource.getrusage(resource.RUSAGE_CHILDREN)
    append_journal(journal, {"run_id": spec.run_id, "status": "STARTED", "argv": list(spec.argv), "bundle_root": str(spec.bundle_root), "cwd": str(study.cwd), "environment": dict(study.environment), "selected_cpu_frequency_governor": study.governor, "manifest_sha256": sha256_bytes(frozen_raw), "binary_sha256": study.binary_sha256, "start_utc": started_at})
    status: int | str = "launch_error"; error: str | None = None; process_cpu = 0.0; observed: list[int] | None = None
    try:
        with stdout_path.open("wb") as stdout, stderr_path.open("wb") as stderr:
            process = subprocess.Popen(spec.argv, stdout=stdout, stderr=stderr, env=study.environment, cwd=study.cwd, preexec_fn=lambda: prepare_child(study.affinity), start_new_session=True)
            observed = child_affinity(process.pid)
            try:
                status = process.wait(timeout=study.timeout_seconds)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL); process.wait(); status = "timeout"; error = f"timed out after {study.timeout_seconds:g} seconds"
    except KeyboardInterrupt:
        if "process" in locals() and process.poll() is None:
            os.killpg(process.pid, signal.SIGKILL); process.wait()
        raise
    except OSError as exception:
        error = str(exception)
    elapsed = time.monotonic() - started; after_usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    process_cpu = after_usage.ru_utime - before_usage.ru_utime + after_usage.ru_stime - before_usage.ru_stime
    after_host = observe_host(study.affinity)
    metrics, metrics_error = (None, None)
    if status == 0:
        invocation_valid, invocation_error = bundle_invocation_and_config(spec.bundle_root, spec.argv)
        if invocation_valid:
            metrics, metrics_error = validate_metrics(spec.bundle_root, stderr_path, process_cpu)
        else:
            metrics_error = invocation_error
    if status == 0 and metrics_error:
        status, error = "metrics_unavailable", metrics_error
    if status == 0:
        affinity_valid, affinity_error = bundle_affinity(spec.bundle_root, study.affinity)
        if not affinity_valid:
            status, error = "affinity_invalid", affinity_error
    record: dict[str, object] = {"run_id": spec.run_id, "argv": list(spec.argv), "start_utc": started_at, "end_utc": datetime.now(timezone.utc).isoformat(timespec="milliseconds"), "status": status, "outcome_class": "UNKNOWN" if status != 0 else "TERMINAL", "error": error, "stdout": str(stdout_path), "stderr": str(stderr_path), "bundle_root": str(spec.bundle_root), "cwd": str(study.cwd), "environment": dict(study.environment), "selected_cpu_frequency_governor": study.governor, "requested_affinity": list(study.affinity), "observed_affinity": observed, "host_observation_before": before_host, "host_observation_after": after_host, "resource_usage": {"child_user_seconds": after_usage.ru_utime - before_usage.ru_utime, "child_system_seconds": after_usage.ru_stime - before_usage.ru_stime, "elapsed_seconds": elapsed, "child_cpu_percent_one_core": process_cpu / elapsed * 100.0 if elapsed > 0 else None}, "metrics": metrics}
    append_journal(journal, {"run_id": spec.run_id, "status": status, "end_utc": record["end_utc"], "error": error})
    return record


def execute(manifest_path: Path, output_root: Path, mode: str) -> int:
    if mode != "operator-controlled":
        raise ValueError("--mode must be operator-controlled")
    private_regular(manifest_path.parent, directory=True); private_regular(manifest_path)
    raw = manifest_path.read_bytes(); spec = parse_manifest(raw); manifest_hash = sha256_bytes(raw)
    verify_inputs(raw, manifest_path, spec)
    if output_root.exists() or output_root.is_symlink():
        raise ValueError("output-root must not already exist")
    if any(run.bundle_root.exists() or run.bundle_root.is_symlink() for run in spec.runs):
        raise ValueError("bundle_root paths must not already exist")
    expected_parent = output_root.resolve()
    if any(run.bundle_root.parent != expected_parent for run in spec.runs):
        raise ValueError("bundle paths must be direct children of output-root")
    with cooperative_lock(spec.binary_sha256):
        output_root.mkdir(mode=0o700); private_regular(output_root, directory=True); fsync_directory(output_root.parent); fsync_directory(output_root)
        snapshot = output_root / "manifest.json"; snapshot.write_bytes(raw); snapshot.chmod(0o600); private_regular(snapshot); snapshot_fd = snapshot.open("rb"); os.fsync(snapshot_fd.fileno()); snapshot_fd.close(); fsync_directory(output_root)
        journal = output_root / "run-journal.jsonl"; journal.touch(mode=0o600); private_regular(journal); records: list[dict[str, object]] = []; stopped = False
        try:
            for run in spec.runs:
                if stopped:
                    row = {"run_id": run.run_id, "argv": list(run.argv), "status": "unattempted", "outcome_class": "UNATTEMPTED", "planned": True, "launched": False}; append_journal(journal, row); records.append(row); continue
                try:
                    verify_inputs(raw, manifest_path, spec)
                except RuntimeError as error:
                    row = {"run_id": run.run_id, "argv": list(run.argv), "status": "integrity_mismatch", "outcome_class": "UNKNOWN", "planned": True, "launched": False, "error": str(error)}; append_journal(journal, row); records.append(row); stopped = True; continue
                try:
                    record = run_one(run, spec, output_root, journal, raw)
                except (OSError, RuntimeError) as error:
                    record = {"run_id": run.run_id, "argv": list(run.argv), "status": "UNKNOWN", "outcome_class": "UNKNOWN", "planned": True, "launched": True, "error": str(error), "cwd": str(spec.cwd), "environment": dict(spec.environment), "selected_cpu_frequency_governor": spec.governor}
                    append_journal(journal, {"run_id": run.run_id, "status": "UNKNOWN", "outcome_class": "UNKNOWN", "error": str(error)})
                record["planned"] = True; record["launched"] = True; records.append(record); stopped = record["status"] != 0
        finally:
            evidence = {"schema_version": 1, "mode": mode, "manifest_sha256": manifest_hash, "binary_sha256": spec.binary_sha256, "operator_trust": spec.operator_trust, "same_uid_scan": "NOT_PERFORMED", "foreign_uid_exclusion": "NOT_VERIFIED", "CPU/GPU isolation": "NOT_CLAIMED", "selected_affinity": list(spec.affinity), "selected_cpu_frequency_governor": spec.governor, "planned_count": len(spec.runs), "launched_count": sum(1 for record in records if record.get("launched") is True), "runs": records}
            evidence_path = output_root / "evidence.json"
            with evidence_path.open("w", encoding="utf-8") as evidence_file:
                evidence_file.write(json.dumps(evidence, indent=2, sort_keys=True) + "\n"); evidence_file.flush(); os.fsync(evidence_file.fileno())
            evidence_path.chmod(0o600); private_regular(evidence_path); fsync_directory(output_root)
    return 1 if any(record["status"] not in (0, "unattempted") for record in records) else 0


def main() -> int:  # noqa: BROAD_EXCEPT_OK
    parser = argparse.ArgumentParser(description="Run an operator-authored SDV manifest serially under a cooperative lock.")
    parser.add_argument("--mode", required=True, choices=("operator-controlled",)); parser.add_argument("--manifest", type=Path, required=True); parser.add_argument("--output-root", type=Path, required=True)
    args = parser.parse_args()
    try:
        return execute(args.manifest, args.output_root, args.mode)
    except (OSError, RuntimeError, ValueError, json.JSONDecodeError) as error:
        print(f"operator study rejected: {error}", file=sys.stderr); return 2


if __name__ == "__main__":
    raise SystemExit(main())
