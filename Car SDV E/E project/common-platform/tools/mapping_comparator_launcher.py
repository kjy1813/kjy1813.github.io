#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns

LAUNCHER_STARTED_NS = perf_counter_ns()

from mapping_comparator_cli import ComparatorInputError, parse, usage
from mapping_comparator_process import (
    ComparatorProcessError,
    Record,
    Stage,
    hash_file,
    late_path,
    path_entry_exists,
    valid_stage_path,
)
from mapping_comparator_provenance import manifest_matches
from mapping_milp_model import JsonValue


def _error(eligibility: str, detail: str) -> Record:
    return {
        "schema_version": 2,
        "record_type": "mapping_comparator_result",
        "eligibility": eligibility,
        "detail": detail,
        "artifact": {"status": "not_created"},
    }


def _worker(arguments: list[str]) -> subprocess.CompletedProcess[str]:
    worker = Path(__file__).with_name("mapping_comparator.py")
    return subprocess.run(
        [sys.executable, str(worker), *arguments],
        check=False, capture_output=True, text=True)


def _decode(stdout: str) -> Record:
    try:
        decoded: JsonValue = json.loads(stdout)
    except json.JSONDecodeError as error:
        raise ComparatorProcessError(detail="worker returned invalid JSON") from error
    if not isinstance(decoded, dict):
        raise ComparatorProcessError(detail="worker result must be an object")
    return decoded


def _manifest_records(record: Record) -> list[dict[str, str]]:
    provenance = record.get("provenance")
    if not isinstance(provenance, dict):
        return []
    files = provenance.get("files")
    if not isinstance(files, list):
        return []
    records: list[dict[str, str]] = []
    for value in files:
        if not isinstance(value, dict):
            return []
        path = value.get("path")
        digest = value.get("sha256")
        if not isinstance(path, str) or not isinstance(digest, str):
            return []
        records.append({"path": path, "sha256": digest})
    return records


def _artifact_record(record: Record) -> Record:
    artifact = record.get("artifact")
    return artifact if isinstance(artifact, dict) else {"status": "not_created"}


def _worker_record_valid(record: Record) -> bool:
    return (
        record.get("schema_version") == 2
        and record.get("record_type") == "mapping_comparator_worker_result"
        and isinstance(record.get("eligibility"), str)
        and isinstance(record.get("artifact"), dict)
        and isinstance(record.get("provenance"), dict)
        and isinstance(record.get("timing"), dict)
    )


def _complete_record(record: Record, stages: list[Stage],
                     elapsed_ns: int) -> Record:
    record["schema_version"] = 2
    record["record_type"] = "mapping_comparator_result"
    worker_timing = record.get("timing")
    record["child_timing"] = record.get("child_timing")
    record["worker_timing"] = worker_timing
    record["timing"] = {
        "clock": "perf_counter_ns",
        "scope": "controller_through_worker_exit_and_final_approval",
        "elapsed_ns": elapsed_ns,
        "stages": [stage.record(LAUNCHER_STARTED_NS) for stage in stages],
        "full_process_wall_claimed": False,
        "excluded_scope": {
            "operations": [
                "controller_result_record_construction",
                "controller_result_serialization",
                "stdout_flush",
                "controller_process_exit",
            ],
            "artifact_publication_included": False,
        },
        "hard_deadline_interrupt": False,
    }
    return record


def run(arguments: list[str]) -> tuple[int, Record]:
    options = parse(arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    staged = late_path(target)
    if path_entry_exists(target) or path_entry_exists(staged):
        return 2, _error(
            "ineligible_path_exists",
            "artifact target and late path must both be absent")

    stages: list[Stage] = []
    worker_started_ns = perf_counter_ns()
    completed = _worker(arguments)
    worker_finished_ns = perf_counter_ns()
    stages.append(Stage("worker_process", worker_started_ns, worker_finished_ns))
    record = _decode(completed.stdout)
    if not _worker_record_valid(record):
        record["eligibility"] = "ineligible_runner_error"
        record["detail"] = "worker returned an invalid schema"
        return 2, _complete_record(
            record, stages, perf_counter_ns() - LAUNCHER_STARTED_NS)
    if record.get("eligibility") == "candidate_staged" \
            and completed.returncode != 0:
        record["eligibility"] = "ineligible_runner_error"
        record["detail"] = "worker candidate claim exited nonzero"
        return 2, _complete_record(
            record, stages, perf_counter_ns() - LAUNCHER_STARTED_NS)
    artifact = _artifact_record(record)
    records = _manifest_records(record)

    worker_eligibility = record.get("eligibility")
    staged_path = artifact.get("staged_path")
    expected_digest = artifact.get("sha256")
    candidate_staged = worker_eligibility == "candidate_staged"
    if candidate_staged and (
            not isinstance(staged_path, str)
            or not isinstance(expected_digest, str)):
        record["eligibility"] = "ineligible_runner_error"
        return 2, _complete_record(
            record, stages, perf_counter_ns() - LAUNCHER_STARTED_NS)
    if candidate_staged and not valid_stage_path(target, Path(staged_path)):
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(
            record, stages, perf_counter_ns() - LAUNCHER_STARTED_NS)

    approval_started_ns = perf_counter_ns()
    provenance_valid = bool(records) and manifest_matches(records)
    staged_digest = (
        hash_file(Path(staged_path)).sha256 if candidate_staged else None)
    approval_finished_ns = perf_counter_ns()
    stages.append(Stage(
        "controller_final_approval_checks",
        approval_started_ns, approval_finished_ns))
    elapsed_ns = approval_finished_ns - LAUNCHER_STARTED_NS
    budget_ns = options.budget_ms * 1_000_000

    if worker_eligibility == "ineligible_provenance" or not provenance_valid:
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(record, stages, elapsed_ns)
    if elapsed_ns >= budget_ns:
        record["eligibility"] = "ineligible_budget_exceeded"
        return 1, _complete_record(record, stages, elapsed_ns)
    if not candidate_staged:
        code = record.get("child_return_code")
        exit_code = code if isinstance(code, int) and code != 0 else completed.returncode
        return (exit_code if exit_code != 0 else 1,
                _complete_record(record, stages, elapsed_ns))
    if staged_digest != expected_digest:
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(record, stages, elapsed_ns)

    artifact.update({
        "status": "approved_staging",
        "path": None,
        "file_sha256": staged_digest,
    })
    record["artifact"] = artifact
    record["eligibility"] = "candidate_approved"
    return 0, _complete_record(record, stages, elapsed_ns)


def main() -> int:
    try:
        code, record = run(sys.argv[1:])
    except ComparatorInputError as error:
        if str(error) == usage():
            print(error)
            return 0
        print(json.dumps(_error("ineligible_input", str(error)),
                         separators=(",", ":")), flush=True)
        return 2
    except (ComparatorProcessError, OSError) as error:
        print(json.dumps(_error("ineligible_runner_error", str(error)),
                         separators=(",", ":")), flush=True)
        return 2
    print(json.dumps(record, separators=(",", ":")), flush=True)
    return code


if __name__ == "__main__":
    raise SystemExit(main())
