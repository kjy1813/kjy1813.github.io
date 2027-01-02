from __future__ import annotations

import json
import hashlib
import os
import csv
import math
import re
from pathlib import Path
from typing import Final

REQUIRED_BUNDLE_FILES: Final = ("config.json", "manifest.json", "result.csv", "decisions.csv", "source_samples.csv")
PCAS_V1_ARTIFACT_NAME: Final = "decisions.pcas.v1.csv"
PCAS_V1_SCHEMA: Final = "decisions.pcas.v1"
PCAS_V1_HEADER: Final = "run_id,event_sequence,worker_index,outcome,selected_task_id,selected_sequence,selected_enqueue_order,decision_started_ns,decision_completed_ns,decision_duration_ns,requested_wake_ns,actual_resume_ns,wait_duration_ns,wake_reason,idle_started_ns,no_ready_idle_duration_ns,event_status,pcas_action,pcas_fallback_reason,pcas_candidates_evaluated,pcas_baseline_loss_ns,pcas_selected_loss_ns,pcas_execute_loss_ns,pcas_alternative_loss_ns,pcas_wait_loss_ns"
PCAS_V2_ARTIFACT_NAME: Final = "decisions.pcas.v2.csv"
PCAS_V2_SCHEMA: Final = "decisions.pcas.v2"
PCAS_V2_HEADER: Final = "run_id,event_sequence,worker_index,outcome,selected_task_id,selected_sequence,selected_enqueue_order,decision_started_ns,decision_completed_ns,decision_duration_ns,requested_wake_ns,actual_resume_ns,wait_duration_ns,wake_reason,idle_started_ns,no_ready_idle_duration_ns,event_status,pcas_action,pcas_fallback_reason,pcas_candidates_evaluated,pcas_baseline_loss_ns,pcas_selected_loss_ns,pcas_execute_loss_ns,pcas_alternative_loss_ns,pcas_wait_loss_ns,pcas_prediction_steps,pcas_prediction_step_budget"
PCAS_ARTIFACTS: Final = {
    PCAS_V1_ARTIFACT_NAME: (PCAS_V1_SCHEMA, PCAS_V1_HEADER),
    PCAS_V2_ARTIFACT_NAME: (PCAS_V2_SCHEMA, PCAS_V2_HEADER),
}
PCAS_ARTIFACT_NAME: Final = PCAS_V2_ARTIFACT_NAME
PCAS_ARTIFACT_SCHEMA: Final = PCAS_V2_SCHEMA
PCAS_HEADER: Final = PCAS_V2_HEADER
REQUIRED_SUMMARY_COUNTS: Final = (
    "offered_count",
    "deadline_miss_count",
    "dropped_count",
    "completed_on_time_count",
    "late_count",
    "result_freshness_valid_count",
    "result_freshness_stale_count",
    "result_freshness_unknown_count",
    "result_freshness_evaluated_count",
    "result_freshness_known_count",
    "terminal_conservation_count",
    "expired_before_work_count",
    "expired_after_work_count",
    "unfinished_after_drain_count",
)
KNOWN_POLICY_INTERVENTIONS: Final = {
    "pcas-no-counterfactual": ("pcas", "pcas-no-counterfactual"),
    "pcas-no-risk-gate": ("pcas", "pcas-no-risk-gate"),
    "pcas-no-alternative": ("pcas", "pcas-no-alternative"),
    "pcas-no-wait": ("pcas", "pcas-no-wait"),
    "fixed-guard-no-wait": ("fixed-guard", "fixed-guard-no-wait"),
}
CANONICAL_POLICIES: Final = frozenset({
    "fifo",
    "static-priority",
    "edf",
    "fixed-guard",
    "release-edf",
    "cost-slack",
    "pcas",
})


def append_journal(path: Path, row: dict[str, object]) -> None:
    with path.open("a", encoding="utf-8") as journal:
        journal.write(json.dumps(row, sort_keys=True) + "\n")
        journal.flush()
        os.fsync(journal.fileno())


def fsync_directory(path: Path) -> None:
    descriptor = os.open(path, os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
    try:
        os.fsync(descriptor)
    finally:
        os.close(descriptor)


def private_regular(path: Path, *, directory: bool = False) -> None:
    stat_result = path.lstat()
    if stat_result.st_uid != os.geteuid() or stat_result.st_mode & 0o077:
        raise RuntimeError(f"{path} must be owned by the current user and private")
    if directory and not path.is_dir():
        raise RuntimeError(f"{path} must be a directory")
    if not directory and not path.is_file():
        raise RuntimeError(f"{path} must be a regular file")


def _sysfs_values(paths: list[str], unknown: str) -> dict[str, str]:
    values: dict[str, str] = {}
    for path in paths:
        try:
            values[path] = Path(path).read_text(encoding="utf-8").strip()
        except OSError as error:
            values[path] = f"UNKNOWN: {error.strerror or error.__class__.__name__}"
    return values or {"_status": unknown}


def observe_host(affinity: tuple[int, ...]) -> dict[str, object]:  # noqa: ANN401
    scaling = sorted(str(path) for path in Path("/sys/devices/system/cpu").glob("cpu*/cpufreq/scaling_cur_freq"))
    governors = sorted(str(path) for path in Path("/sys/devices/system/cpu").glob("cpu*/cpufreq/scaling_governor"))
    thermal = sorted(str(path) for path in Path("/sys/class/thermal").glob("thermal_zone*/temp"))
    try:
        loadavg: object = list(os.getloadavg())
    except OSError as error:
        loadavg = f"UNKNOWN: {error.strerror or error.__class__.__name__}"
    return {
        "cpu_frequency_scaling_cur_freq": _sysfs_values(scaling, "UNKNOWN_NO_FILES"),
        "cpu_frequency_governors": _sysfs_values(governors, "UNKNOWN_NO_FILES"),
        "thermal": _sysfs_values(thermal, "UNKNOWN_NO_FILES"),
        "loadavg": loadavg,
        "requested_affinity": list(affinity),
        "observed_affinity": sorted(os.sched_getaffinity(0)),
    }


def child_affinity(pid: int) -> list[int] | None:
    try:
        status = Path(f"/proc/{pid}/status").read_text(encoding="utf-8")
    except OSError:
        return None
    for line in status.splitlines():
        if line.startswith("Cpus_allowed_list:"):
            cpus: list[int] = []
            for part in line.split(":", 1)[1].strip().split(","):
                bounds = part.split("-")
                if len(bounds) == 1 and bounds[0].isdigit():
                    cpus.append(int(bounds[0]))
                elif len(bounds) == 2 and all(bound.isdigit() for bound in bounds):
                    cpus.extend(range(int(bounds[0]), int(bounds[1]) + 1))
            return cpus
    return None


def normalized_cpu_list(value: object) -> list[int] | None:
    if not isinstance(value, str) or not value:
        return None
    result: list[int] = []
    for part in value.split(","):
        match = re.fullmatch(r"(\d+)(?:-(\d+))?", part.strip())
        if match is None:
            return None
        start = int(match.group(1))
        end = int(match.group(2) or match.group(1))
        if end < start:
            return None
        result.extend(range(start, end + 1))
    return sorted(set(result))


def bundle_affinity(bundle: Path, requested: tuple[int, ...]) -> tuple[bool, str]:
    try:
        manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        return False, f"bundle manifest unavailable for affinity: {error}"
    if not isinstance(manifest, dict):
        return False, "bundle manifest must be an object"
    normalized = manifest.get("normalized_config")
    if not isinstance(normalized, dict):
        return False, "bundle manifest lacks normalized_config"
    observed = normalized_cpu_list(normalized.get("observed_cpu_list"))
    if observed is None:
        return False, "bundle manifest lacks a valid observed_cpu_list"
    expected = sorted(set(requested))
    if observed != expected:
        return False, f"bundle observed_cpu_list {observed} does not match requested affinity {expected}"
    return True, ""


def _flag_value(argv: list[str], flag: str) -> str | None:
    indices = [index for index, value in enumerate(argv) if value == flag]
    return argv[indices[0] + 1] if len(indices) == 1 and indices[0] + 1 < len(argv) else None


def bundle_invocation_and_config(bundle: Path, expected_argv: tuple[str, ...] | list[str]) -> tuple[bool, str]:
    try:
        manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
        config = json.loads((bundle / "config.json").read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        return False, f"bundle invocation/config unavailable: {error}"
    if not isinstance(manifest, dict) or not isinstance(config, dict):
        return False, "bundle invocation/config must be objects"
    invocation = manifest.get("invocation")
    actual_argv = invocation.get("argv") if isinstance(invocation, dict) else None
    launched_argv = list(expected_argv)
    if actual_argv != launched_argv:
        return False, "bundle invocation.argv does not equal launched argv, including argv[0]"
    normalized = manifest.get("normalized_config")
    if not isinstance(normalized, dict) or normalized != config:
        return False, "bundle normalized_config does not equal config.json"
    config_hash = manifest.get("normalized_config_sha256")
    actual_hash = hashlib.sha256((bundle / "config.json").read_bytes()).hexdigest()
    if config_hash != actual_hash:
        return False, "bundle normalized_config_sha256 does not match config.json"
    fields = ("run_id", "repetitions", "jobs", "work_iterations", "workers", "queue_capacity", "policy", "tracing_enabled", "period_ns", "relative_deadline_ns")
    expected_fields = dict(zip(fields, launched_argv[1:11], strict=False))
    expected_fields["tracing_enabled"] = launched_argv[8] == "on"
    for field, expected in expected_fields.items():
        if field == "policy":
            continue
        expected_value = expected if field in {"run_id", "tracing_enabled"} else int(expected)
        if config.get(field) != expected_value:
            return False, f"bundle normalized_config {field} does not match launched argv"
    launched_policy = launched_argv[7]
    config_policy = config.get("policy")
    if launched_policy in KNOWN_POLICY_INTERVENTIONS:
        expected_base, expected_intervention = KNOWN_POLICY_INTERVENTIONS[launched_policy]
        if config_policy != expected_base:
            return False, "bundle normalized_config base policy does not match launched intervention"
        if config.get("policy_name") != launched_policy:
            return False, "bundle normalized_config policy_name does not match launched intervention"
        if config.get("policy_intervention") != expected_intervention:
            return False, "bundle normalized_config policy_intervention does not match launched intervention"
    elif launched_policy not in CANONICAL_POLICIES:
        return False, "bundle normalized_config contains an unsupported policy intervention"
    elif config_policy != launched_policy:
        return False, "bundle normalized_config policy does not match launched argv"
    elif "policy_name" in config and config.get("policy_name") != launched_policy:
        return False, "bundle normalized_config policy_name does not match launched argv"
    elif "policy_intervention" in config and config.get("policy_intervention") != "none":
        return False, "bundle normalized_config policy_intervention does not match canonical policy"
    seed = _flag_value(launched_argv, "--seed")
    if seed is None or config.get("seed") != int(seed):
        return False, "bundle normalized_config seed does not match launched argv"
    freshness_fields = {"result_freshness_limit_ns": "--result-freshness-limit-ns", "source_sample_period_ns": "--source-sample-period-ns"}
    for field, flag in freshness_fields.items():
        value = _flag_value(launched_argv, flag)
        if value is None or config.get(field) != int(value):
            return False, f"bundle freshness config {field} does not match launched argv"
    if manifest.get("result_freshness_metric_status") != "CONFIGURED":
        return False, "bundle does not record configured result freshness"
    return True, ""


def _summary(stderr: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    for line in stderr.read_text(encoding="utf-8").splitlines():
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        if key and key in REQUIRED_SUMMARY_COUNTS or key in {"result_freshness_metric_status"}:
            if key in values:
                raise ValueError(f"summary repeats {key}")
            values[key] = value
    return values


def _count(values: dict[str, str], key: str) -> int:
    value = values.get(key)
    if value is None or not value.isdigit():
        raise ValueError(f"summary has invalid {key}")
    return int(value)


def _latency_samples(bundle: Path) -> list[float]:
    with (bundle / "result.csv").open(newline="", encoding="utf-8") as result_file:
        rows = csv.DictReader(result_file)
        if rows.fieldnames is None or "actual_response_ns" not in rows.fieldnames:
            raise ValueError("result.csv lacks actual_response_ns")
        samples: list[float] = []
        for row in rows:
            if row.get("terminal_status") not in {"COMPLETED_ON_TIME", "LATE"}:
                continue
            raw = row.get("actual_response_ns", "")
            if raw:
                value = float(raw) / 1_000_000.0
                if not math.isfinite(value) or value < 0:
                    raise ValueError("result.csv has invalid actual_response_ns")
                samples.append(value)
        return samples


def _verify_artifact_hashes(bundle: Path, manifest: dict[str, object]) -> None:
    artifacts = manifest.get("artifacts")
    if not isinstance(artifacts, list):
        raise ValueError("manifest.json lacks artifact hashes")
    expected_names = {"config.json", "result.csv", "decisions.csv", "source_samples.csv"}
    optional_names = set(PCAS_ARTIFACTS)
    seen: set[str] = set()
    pcas_name: str | None = None
    for artifact in artifacts:
        if not isinstance(artifact, dict):
            raise ValueError("manifest artifact entry must be an object")
        raw_path = artifact.get("path")
        digest = artifact.get("sha256")
        if not isinstance(raw_path, str) or not isinstance(digest, str):
            raise ValueError("manifest artifact entry lacks path or sha256")
        path = Path(raw_path)
        if path.parent != bundle or path.name not in expected_names | optional_names or path.name in seen:
            raise ValueError("manifest artifact path is not a unique bundle artifact")
        if path.name in PCAS_ARTIFACTS:
            expected_schema, expected_header = PCAS_ARTIFACTS[path.name]
            if pcas_name is not None:
                raise ValueError("manifest contains multiple PCAS sidecar versions")
            if artifact.get("schema") != expected_schema:
                raise ValueError(f"manifest artifact {path.name} has invalid schema")
            pcas_name = path.name
        elif "schema" in artifact:
            raise ValueError(f"manifest artifact {path.name} has an unexpected schema")
        if len(digest) != 64 or any(character not in "0123456789abcdef" for character in digest):
            raise ValueError(f"manifest artifact {path.name} has invalid sha256")
        if artifact.get("checksum_status") != "AVAILABLE":
            raise ValueError(f"manifest artifact {path.name} checksum is unavailable")
        if path.name in PCAS_ARTIFACTS:
            private_regular(path)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"manifest artifact {path.name} sha256 does not match file")
        if path.name in PCAS_ARTIFACTS:
            with path.open(encoding="utf-8", newline="") as pcas_file:
                if pcas_file.readline().rstrip("\r\n") != expected_header:
                    raise ValueError(f"manifest artifact {path.name} has an invalid schema header")
        seen.add(path.name)
    if not expected_names <= seen:
        raise ValueError("manifest artifact hashes are incomplete")


def _result_rows(bundle: Path, offered: int) -> dict[str, int]:
    counts: dict[str, int] = {}
    identities: set[tuple[str, str, int]] = set()
    with (bundle / "result.csv").open(newline="", encoding="utf-8") as result_file:
        rows = csv.DictReader(result_file)
        required = {"run_id", "task_id", "sequence", "terminal_status"}
        if rows.fieldnames is None or not required <= set(rows.fieldnames):
            raise ValueError("result.csv lacks released-job identity columns")
        for row in rows:
            run_id, task_id, raw_sequence = row.get("run_id"), row.get("task_id"), row.get("sequence")
            if not run_id or not task_id or raw_sequence is None or not raw_sequence.isdigit():
                raise ValueError("result.csv has an invalid released-job identity")
            identity = (run_id, task_id, int(raw_sequence))
            if identity in identities:
                raise ValueError("result.csv contains duplicate released-job identities")
            identities.add(identity)
            status = row.get("terminal_status")
            if status not in {"COMPLETED_ON_TIME", "LATE", "DROPPED", "DROPPED_QUEUE_FULL", "DROPPED_HANDLER_FAILED", "DROPPED_RESULT_CLOCK_UNKNOWN", "EXPIRED_BEFORE_WORK", "EXPIRED_AFTER_WORK", "EXPIRED_RESULT_FRESHNESS_LIMIT", "UNFINISHED_AFTER_DRAIN"}:
                raise ValueError("result.csv has an invalid terminal_status")
            category = "DROPPED" if status.startswith("DROPPED") else "EXPIRED_AFTER_WORK" if status == "EXPIRED_RESULT_FRESHNESS_LIMIT" else status
            counts[category] = counts.get(category, 0) + 1
    if len(identities) != offered:
        raise ValueError("result.csv released-job row count does not equal offered_count")
    return counts


def _freshness_evidence(bundle: Path, offered: int) -> dict[str, int]:
    evidence_counts = {"VALID": 0, "STALE": 0, "UNKNOWN": 0, "NOT_EVALUATED": 0}
    source_fields = ("source_id", "signal_id", "source_sequence", "source_timestamp_ns", "source_clock_domain_id", "result_freshness_limit_ns")
    check_fields = ("result_check_timestamp_ns", "result_check_clock_domain_id", "clock_comparison_status", "configured_clock_offset_uncertainty_ns", "freshness_uncertainty_limit_ns", "result_age_ns")
    with (bundle / "result.csv").open(newline="", encoding="utf-8") as result_file:
        rows = csv.DictReader(result_file)
        required = set(source_fields) | set(check_fields) | {"result_freshness_outcome", "result_freshness_reason", "terminal_status"}
        if rows.fieldnames is None or not required <= set(rows.fieldnames):
            raise ValueError("result.csv lacks freshness evidence columns")
        row_count = 0
        for row in rows:
            row_count += 1
            outcome = row.get("result_freshness_outcome", "")
            if outcome not in evidence_counts:
                raise ValueError("result.csv has an invalid freshness outcome")
            if any(not row.get(field) for field in source_fields):
                raise ValueError("result.csv lacks source freshness evidence")
            if not row["source_sequence"].isdigit() or not row["source_timestamp_ns"].isdigit() or not row["result_freshness_limit_ns"].isdigit() or int(row["result_freshness_limit_ns"]) <= 0:
                raise ValueError("result.csv has invalid source freshness values")
            terminal_status = row.get("terminal_status")
            if outcome == "NOT_EVALUATED":
                if terminal_status not in {"DROPPED_QUEUE_FULL", "EXPIRED_BEFORE_WORK", "UNFINISHED_AFTER_DRAIN"}:
                    raise ValueError("NOT_EVALUATED freshness is only valid for pre-work terminal rows")
                if any(row.get(field) for field in check_fields) or row.get("result_freshness_reason"):
                    raise ValueError("NOT_EVALUATED freshness row contains check evidence")
            else:
                if any(not row.get(field) for field in check_fields):
                    raise ValueError(f"{outcome} freshness row lacks check evidence")
                if not row["result_check_timestamp_ns"].isdigit() or not row["configured_clock_offset_uncertainty_ns"].isdigit() or not row["freshness_uncertainty_limit_ns"].isdigit():
                    raise ValueError(f"{outcome} freshness row has invalid check values")
                if row["clock_comparison_status"] not in {"SAME_DOMAIN", "INCOMPARABLE"}:
                    raise ValueError("result.csv has an invalid clock comparison status")
                if outcome == "VALID" and terminal_status not in {"COMPLETED_ON_TIME", "LATE"}:
                    raise ValueError("VALID freshness does not match terminal status")
                if outcome == "STALE":
                    if terminal_status != "EXPIRED_RESULT_FRESHNESS_LIMIT" or not row["result_age_ns"].isdigit() or int(row["result_age_ns"]) <= int(row["result_freshness_limit_ns"]):
                        raise ValueError("STALE freshness does not match terminal evidence")
                if outcome == "UNKNOWN":
                    if terminal_status != "DROPPED_RESULT_CLOCK_UNKNOWN" or row.get("result_freshness_reason") not in {"CLOCK_DOMAIN_INCOMPARABLE", "SOURCE_TIME_AFTER_CHECK", "CLOCK_UNCERTAINTY_INSUFFICIENT"}:
                        raise ValueError("UNKNOWN freshness does not match terminal evidence")
            evidence_counts[outcome] += 1
    if row_count != offered:
        raise ValueError("freshness evidence row count does not equal offered_count")
    return evidence_counts


def validate_metrics(bundle: Path, stderr: Path, process_cpu_seconds: float) -> tuple[dict[str, object] | None, str | None]:
    try:
        private_regular(bundle, directory=True)
        for name in REQUIRED_BUNDLE_FILES:
            private_regular(bundle / name)
        manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
        terminal_status = manifest.get("status", manifest.get("state")) if isinstance(manifest, dict) else None
        if terminal_status != "PASS":
            raise ValueError("manifest.json must contain terminal PASS status")
        _verify_artifact_hashes(bundle, manifest)
        summary = _summary(stderr)
        missing = [key for key in REQUIRED_SUMMARY_COUNTS if key not in summary]
        if missing:
            raise ValueError(f"stderr summary is incomplete: {', '.join(missing)}")
        counts = {key: _count(summary, key) for key in REQUIRED_SUMMARY_COUNTS}
        samples = _latency_samples(bundle)
    except (OSError, RuntimeError, UnicodeDecodeError, UnicodeError, ValueError, json.JSONDecodeError) as error:
        return None, f"metrics bundle is unavailable: {error}"
    offered = counts["offered_count"]
    try:
        result_counts = _result_rows(bundle, offered)
        freshness_evidence = _freshness_evidence(bundle, offered)
    except (OSError, UnicodeError, UnicodeDecodeError, ValueError) as error:
        return None, f"metrics bundle is unavailable: {error}"
    valid_completion = counts["completed_on_time_count"] + counts["late_count"]
    if offered <= 0:
        return None, "metrics denominator is zero: offered_count"
    if any(value > offered for value in counts.values()):
        return None, "summary count exceeds offered_count"
    if counts["terminal_conservation_count"] != offered:
        return None, "terminal conservation does not equal offered_count"
    expected_result_counts = {
        "COMPLETED_ON_TIME": counts["completed_on_time_count"],
        "LATE": counts["late_count"],
        "DROPPED": counts["dropped_count"],
        "EXPIRED_BEFORE_WORK": counts["expired_before_work_count"],
        "EXPIRED_AFTER_WORK": counts["expired_after_work_count"],
        "UNFINISHED_AFTER_DRAIN": counts["unfinished_after_drain_count"],
    }
    if result_counts != {status: count for status, count in expected_result_counts.items() if count}:
        return None, "result.csv terminal statuses do not match stderr summary counts"
    if counts["deadline_miss_count"] != offered - result_counts.get("COMPLETED_ON_TIME", 0):
        return None, "deadline_miss_count does not match non-completed terminal rows"
    if freshness_evidence["VALID"] != counts["result_freshness_valid_count"] or freshness_evidence["STALE"] != counts["result_freshness_stale_count"] or freshness_evidence["UNKNOWN"] != counts["result_freshness_unknown_count"]:
        return None, "result.csv freshness outcomes do not match summary counts"
    if counts["result_freshness_evaluated_count"] != sum(freshness_evidence[outcome] for outcome in ("VALID", "STALE", "UNKNOWN")):
        return None, "freshness evaluated count does not match result.csv evidence"
    if freshness_evidence["NOT_EVALUATED"] != offered - counts["result_freshness_evaluated_count"]:
        return None, "result.csv NOT_EVALUATED count does not match freshness denominator"
    known = counts["result_freshness_known_count"]
    known_denominator = counts["result_freshness_valid_count"] + counts["result_freshness_stale_count"]
    if known != known_denominator:
        return None, "freshness known count must equal valid plus stale"
    if counts["result_freshness_evaluated_count"] != known + counts["result_freshness_unknown_count"]:
        return None, "freshness evaluated count must equal known plus unknown"
    if counts["result_freshness_evaluated_count"] > offered:
        return None, "freshness evaluated count exceeds offered_count"
    if len(samples) != valid_completion:
        return None, "latency sample count must equal completed_on_time_count plus late_count"
    latency_status = "AVAILABLE" if valid_completion else "UNAVAILABLE"
    return {
        "offered_count": offered,
        "deadline_miss_count": counts["deadline_miss_count"],
        "latency_samples_ms": samples if samples else None,
        "latency_samples_ms_count": len(samples),
        "latency_metric_status": latency_status,
        "latency_source": "result.csv actual_response_ns",
        "drop_count": counts["dropped_count"],
        "freshness_valid_count": counts["result_freshness_valid_count"],
        "freshness_stale_count": counts["result_freshness_stale_count"],
        "freshness_unknown_count": counts["result_freshness_unknown_count"],
        "freshness_evaluated_count": counts["result_freshness_evaluated_count"],
        "freshness_known_count": counts["result_freshness_known_count"],
        "freshness_not_evaluated_count": offered - counts["result_freshness_evaluated_count"],
        "freshness_known_coverage": known / offered,
        "freshness_violation_rate": counts["result_freshness_stale_count"] / known_denominator if known_denominator else None,
        "freshness_violation_rate_denominator": "valid_plus_stale",
        "delivered_valid_completion_count": valid_completion,
        "process_cpu_seconds": process_cpu_seconds,
    }, None
