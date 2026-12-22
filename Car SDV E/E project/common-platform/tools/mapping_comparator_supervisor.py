#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns

SUPERVISOR_STARTED_NS = perf_counter_ns()

from mapping_comparator_cli import ComparatorInputError, parse, usage
from mapping_comparator_process import (
    ComparatorProcessError,
    Record,
    Stage,
    hash_file,
    late_path,
    path_entry_exists,
    publish_no_replace,
    valid_stage_path,
)
from mapping_comparator_provenance import manifest_matches
from mapping_milp_model import JsonValue


def _error(eligibility: str, detail: str) -> Record:
    return {
        "schema_version": 3,
        "record_type": "mapping_comparator_result",
        "eligibility": eligibility,
        "detail": detail,
        "artifact": {"status": "not_created"},
    }


def _controller(arguments: list[str]) -> subprocess.CompletedProcess[str]:
    controller = Path(__file__).with_name("mapping_comparator_launcher.py")
    return subprocess.run(
        [sys.executable, str(controller), *arguments],
        check=False, capture_output=True, text=True)


def _decode(stdout: str) -> Record:
    try:
        decoded: JsonValue = json.loads(stdout)
    except json.JSONDecodeError as error:
        raise ComparatorProcessError(
            detail="controller returned invalid JSON") from error
    if not isinstance(decoded, dict):
        raise ComparatorProcessError(detail="controller result must be an object")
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


def cleanup_stage(staged: Path) -> Record:
    try:
        staged.unlink()
    except OSError as error:
        return {"status": "retained", "detail": str(error)}
    return {"status": "removed"}


def _complete_record(record: Record, stages: list[Stage],
                     elapsed_ns: int) -> Record:
    record["controller_timing"] = record.get("timing")
    record["timing"] = {
        "clock": "perf_counter_ns",
        "scope": "supervisor_through_controller_exit_and_final_approval",
        "elapsed_ns": elapsed_ns,
        "stages": [stage.record(SUPERVISOR_STARTED_NS) for stage in stages],
        "post_approval_stages": [],
        "full_process_wall_claimed": False,
        "excluded_scope": (
            "post-approval publication, supervisor JSON serialization, stdout "
            "flush, and supervisor process exit"
        ),
        "hard_deadline_interrupt": False,
    }
    return record


def run(arguments: list[str]) -> tuple[int, Record]:
    options = parse(arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    stale = late_path(target)
    if path_entry_exists(target) or path_entry_exists(stale):
        return 2, _error(
            "ineligible_path_exists",
            "artifact target and legacy late path must both be absent")

    stages: list[Stage] = []
    controller_started_ns = perf_counter_ns()
    completed = _controller(arguments)
    controller_finished_ns = perf_counter_ns()
    stages.append(Stage(
        "controller_process", controller_started_ns, controller_finished_ns))
    record = _decode(completed.stdout)
    records = _manifest_records(record)
    artifact = _artifact_record(record)
    controller_eligibility = record.get("eligibility")
    staged_value = artifact.get("staged_path")
    expected_digest = artifact.get("sha256")
    approved = controller_eligibility == "candidate_approved"

    if approved and (
            not isinstance(staged_value, str)
            or not isinstance(expected_digest, str)):
        record["eligibility"] = "ineligible_runner_error"
        return 2, _complete_record(
            record, stages, perf_counter_ns() - SUPERVISOR_STARTED_NS)
    staged = Path(staged_value) if isinstance(staged_value, str) else None
    if approved and (staged is None or not valid_stage_path(target, staged)):
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(
            record, stages, perf_counter_ns() - SUPERVISOR_STARTED_NS)

    approval_started_ns = perf_counter_ns()
    provenance_valid = bool(records) and manifest_matches(records)
    staged_digest = hash_file(staged).sha256 if approved and staged else None
    approval_finished_ns = perf_counter_ns()
    stages.append(Stage(
        "supervisor_final_approval_checks",
        approval_started_ns, approval_finished_ns))
    elapsed_ns = approval_finished_ns - SUPERVISOR_STARTED_NS
    budget_ns = options.budget_ms * 1_000_000

    if controller_eligibility == "ineligible_provenance" or not provenance_valid:
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(record, stages, elapsed_ns)
    if elapsed_ns >= budget_ns:
        record["eligibility"] = "ineligible_budget_exceeded"
        return 1, _complete_record(record, stages, elapsed_ns)
    if not approved:
        code = record.get("child_return_code")
        invalid_code = code if isinstance(code, int) and code != 0 else completed.returncode
        return (invalid_code if invalid_code != 0 else 1,
                _complete_record(record, stages, elapsed_ns))
    if completed.returncode != 0 or staged_digest != expected_digest:
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_record(record, stages, elapsed_ns)

    publish_started_ns = perf_counter_ns()
    publish_no_replace(staged, target)
    cleanup = cleanup_stage(staged)
    publish_finished_ns = perf_counter_ns()
    post_approval = [Stage(
        "artifact_publish", publish_started_ns, publish_finished_ns)]
    artifact.update({
        "status": "written",
        "path": str(target),
        "staged_path": None if cleanup.get("status") == "removed" else str(staged),
        "file_sha256": staged_digest,
        "cleanup": cleanup,
    })
    record["artifact"] = artifact
    record["eligibility"] = "approval_within_budget"
    completed_record = _complete_record(record, stages, elapsed_ns)
    timing = completed_record["timing"]
    assert isinstance(timing, dict)
    timing["post_approval_stages"] = [
        stage.record(SUPERVISOR_STARTED_NS) for stage in post_approval]
    return 0, completed_record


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
