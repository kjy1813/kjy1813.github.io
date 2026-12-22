#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns

from mapping_comparator_cli import ComparatorInputError, parse, usage as comparator_usage
from mapping_comparator_process import (
    ComparatorProcessError,
    Record,
    hash_file,
    late_path,
    path_entry_exists,
)
from mapping_milp_model import JsonValue


def usage() -> str:
    return comparator_usage().replace(
        "mapping_comparator_supervisor.py",
        "mapping_comparator_outer_harness.py [--supervisor-runner PATH]",
    )


def _error(classification: str, detail: str) -> Record:
    return {
        "schema_version": 4,
        "record_type": "mapping_comparator_outer_result",
        "classification": classification,
        "detail": detail,
        "trusted_production_claim": False,
        "artifact": {"status": "not_created"},
    }


def _harness_arguments(arguments: list[str]) -> tuple[Path, list[str]]:
    remaining = list(arguments)
    runner = Path(__file__).with_name("mapping_comparator_supervisor.py")
    if "--supervisor-runner" not in remaining:
        return runner, remaining
    index = remaining.index("--supervisor-runner")
    if index + 1 >= len(remaining):
        raise ComparatorInputError(detail="missing value for --supervisor-runner")
    runner = Path(remaining[index + 1])
    del remaining[index:index + 2]
    if "--supervisor-runner" in remaining:
        raise ComparatorInputError(detail="duplicate --supervisor-runner")
    return runner, remaining


def _decode(stdout: str) -> Record:
    try:
        decoded: JsonValue = json.loads(stdout)
    except json.JSONDecodeError as error:
        raise ComparatorProcessError(
            detail="supervisor returned invalid JSON") from error
    if not isinstance(decoded, dict):
        raise ComparatorProcessError(detail="supervisor result must be an object")
    return decoded


def _artifact_record(record: Record) -> Record:
    artifact = record.get("artifact")
    return artifact if isinstance(artifact, dict) else {"status": "not_created"}


def _dependency_status(record: Record) -> str:
    provenance = record.get("provenance")
    if not isinstance(provenance, dict):
        return "unavailable"
    status = provenance.get("dependency_proof_status")
    return status if status in ("complete", "partial", "unavailable") \
        else "unavailable"


def _observation(target: Path, supervisor_artifact: Record,
                 status: str) -> Record:
    expected = supervisor_artifact.get("sha256")
    observed = hash_file(target).sha256
    return {
        "status": status,
        "path": str(target),
        "sha256_after_exit": observed,
        "supervisor_sha256": expected,
        "hash_matches_supervisor": isinstance(expected, str)
        and observed == expected,
        "same_inode_guaranteed": False,
        "toctou_limit": (
            "post-exit path hashing cannot prove the same inode against "
            "same-user path replacement"
        ),
    }


def _result_base(record: Record, return_code: int, elapsed_ns: int,
                 budget_ms: int, stderr: str) -> Record:
    return {
        "schema_version": 4,
        "record_type": "mapping_comparator_outer_result",
        "trusted_production_claim": False,
        "supervisor_return_code": return_code,
        "supervisor_stderr": stderr,
        "supervisor": record,
        "external_e2e": {
            "clock": "perf_counter_ns",
            "scope": (
                "outer_before_supervisor_spawn_through_stdout_capture_and_exit"
            ),
            "elapsed_ns": elapsed_ns,
            "target_ms": budget_ms,
            "complete_supervisor_subprocess": True,
            "excluded_scope": "outer harness JSON serialization, stdout, and exit",
        },
    }


def run(arguments: list[str]) -> tuple[int, Record]:
    runner, comparator_arguments = _harness_arguments(arguments)
    options = parse(
        comparator_arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    if path_entry_exists(target) or path_entry_exists(late_path(target)):
        record = _error(
            "refused_preexisting_path",
            "artifact target and legacy late path must both be absent")
        record["artifact"] = {
            "status": "preexisting_preserved", "path": str(target)}
        return 2, record

    started_ns = perf_counter_ns()
    completed = subprocess.run(
        [sys.executable, str(runner), *comparator_arguments],
        check=False, capture_output=True, text=True)
    finished_ns = perf_counter_ns()
    elapsed_ns = finished_ns - started_ns
    supervisor = _decode(completed.stdout)
    result = _result_base(
        supervisor, completed.returncode, elapsed_ns,
        options.budget_ms, completed.stderr)
    supervisor_classification = supervisor.get("eligibility")
    artifact = _artifact_record(supervisor)

    if completed.returncode != 0 \
            or supervisor_classification != "approval_within_budget":
        classification = (
            "benchmark_proof_unavailable"
            if supervisor_classification == "benchmark_proof_unavailable"
            else "supervisor_rejected"
        )
        result["classification"] = classification
        if path_entry_exists(target) and target.is_file():
            result["artifact"] = _observation(
                target, artifact, "unexpected_artifact_preserved")
        else:
            result["artifact"] = artifact
        code = completed.returncode if completed.returncode != 0 else 1
        return code, result

    artifact_path = artifact.get("path")
    if artifact_path != str(target) or not target.is_file():
        result["classification"] = "posthoc_artifact_missing"
        result["artifact"] = artifact
        return 1, result
    observation = _observation(target, artifact, "observed_after_exit")
    result["artifact"] = observation
    if observation.get("hash_matches_supervisor") is not True:
        result["classification"] = "posthoc_artifact_mismatch"
        observation["status"] = "posthoc_ineligible_preserved"
        return 1, result
    if elapsed_ns >= options.budget_ms * 1_000_000:
        result["classification"] = "posthoc_ineligible"
        observation["status"] = "posthoc_ineligible_preserved"
        return 1, result

    dependency_status = _dependency_status(supervisor)
    result["classification"] = (
        "within_target_posthoc_observed"
        if dependency_status == "complete"
        else f"within_target_provenance_{dependency_status}"
    )
    observation["status"] = "within_target_posthoc_observed"
    return 0, result


def main() -> int:
    if sys.argv[1:] == ["--help"]:
        print(usage())
        return 0
    try:
        code, record = run(sys.argv[1:])
    except ComparatorInputError as error:
        print(json.dumps(_error("input_error", str(error)),
                         separators=(",", ":")), flush=True)
        return 2
    except (ComparatorProcessError, OSError) as error:
        print(json.dumps(_error("harness_error", str(error)),
                         separators=(",", ":")), flush=True)
        return 2
    print(json.dumps(record, separators=(",", ":")), flush=True)
    return code


if __name__ == "__main__":
    raise SystemExit(main())
