#!/usr/bin/env python3

# noqa: SIZE_OK - final approval and publication remain one auditable state machine.

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns

SUPERVISOR_STARTED_NS = perf_counter_ns()

from mapping_comparator_cli import ComparatorInputError, parse, usage
from mapping_comparator_process import (
    ComparatorProcessError, Record, Stage, late_path, path_entry_exists,
    valid_stage_path)
from mapping_comparator_provenance import manifest_matches
from mapping_comparator_stage import (
    CanonicalMayExistError, InspectedStage, PublicationCapabilityUnavailable,
    cleanup_stage, inspect_stage, publish_inspected_no_replace, stage_snapshot)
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


def _controller_record_valid(record: Record) -> bool:
    return (
        record.get("schema_version") == 2
        and record.get("record_type") == "mapping_comparator_result"
        and isinstance(record.get("eligibility"), str)
        and isinstance(record.get("artifact"), dict)
        and isinstance(record.get("provenance"), dict)
        and isinstance(record.get("timing"), dict)
    )


def _record_rejection(record: Record, eligibility: str) -> Stage | None:
    artifact = _artifact_record(record)
    staged_value = artifact.get("staged_path")
    artifact["rejection"] = eligibility
    if not isinstance(staged_value, str):
        artifact["cleanup"] = {
            "status": "not_applicable", "reason": "no_staged_path"}
        record["artifact"] = artifact
        return None
    started_ns = perf_counter_ns()
    artifact.update({
        "status": "rejected_staging",
        "staged_path": staged_value,
        "cleanup": cleanup_stage(Path(staged_value)),
    })
    record["artifact"] = artifact
    return Stage(
        "rejected_artifact_retention", started_ns, perf_counter_ns())


def _complete_rejection(record: Record, stages: list[Stage],
                        elapsed_ns: int) -> Record:
    eligibility = record.get("eligibility")
    assert isinstance(eligibility, str)
    cleanup_stage_record = _record_rejection(record, eligibility)
    completed_record = _complete_record(record, stages, elapsed_ns)
    timing = completed_record["timing"]
    assert isinstance(timing, dict)
    timing["post_rejection_stages"] = (
        [] if cleanup_stage_record is None else
        [cleanup_stage_record.record(SUPERVISOR_STARTED_NS)])
    return completed_record


def _complete_record(record: Record, stages: list[Stage],
                     elapsed_ns: int) -> Record:
    record["schema_version"] = 3
    record["record_type"] = "mapping_comparator_result"
    record["controller_timing"] = record.get("timing")
    record["timing"] = {
        "clock": "perf_counter_ns",
        "scope": "supervisor_through_controller_exit_and_final_approval",
        "elapsed_ns": elapsed_ns,
        "stages": [stage.record(SUPERVISOR_STARTED_NS) for stage in stages],
        "post_approval_stages": [],
        "post_rejection_stages": [],
        "full_process_wall_claimed": False,
        "excluded_scope": {
            "operations": [
                "post_approval_publication",
                "post_rejection_retention_recording",
                "supervisor_result_record_construction",
                "supervisor_result_serialization",
                "stdout_flush",
                "supervisor_process_exit",
            ],
            "artifact_timing_classification_embedded": False,
        },
        "hard_deadline_interrupt": False,
    }
    return record


def _finish_approval_stage(stages: list[Stage], started_ns: int) -> int:
    finished_ns = perf_counter_ns()
    stages.append(Stage(
        "supervisor_final_approval_checks", started_ns, finished_ns))
    return finished_ns - SUPERVISOR_STARTED_NS


def run(arguments: list[str]) -> tuple[int, Record]:
    options = parse(arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    stale = late_path(target)
    if path_entry_exists(target) or path_entry_exists(stale):
        return 2, _error(
            "ineligible_path_exists",
            "artifact target and legacy late path must both be absent")

    snapshot = stage_snapshot(target)
    stages: list[Stage] = []
    controller_started_ns = perf_counter_ns()
    completed = _controller(arguments)
    controller_finished_ns = perf_counter_ns()
    stages.append(Stage(
        "controller_process", controller_started_ns, controller_finished_ns))
    record = _decode(completed.stdout)
    if not _controller_record_valid(record):
        record["eligibility"] = "ineligible_runner_error"
        record["detail"] = "controller returned an invalid schema"
        return 2, _complete_rejection(
            record, stages, perf_counter_ns() - SUPERVISOR_STARTED_NS)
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
        elapsed_ns = perf_counter_ns() - SUPERVISOR_STARTED_NS
        return 2, _complete_rejection(record, stages, elapsed_ns)
    staged = Path(staged_value) if isinstance(staged_value, str) else None
    if approved and (staged is None or not valid_stage_path(target, staged)):
        record["eligibility"] = "ineligible_provenance"
        elapsed_ns = perf_counter_ns() - SUPERVISOR_STARTED_NS
        return 1, _complete_rejection(record, stages, elapsed_ns)

    approval_started_ns = perf_counter_ns()
    provenance_valid = bool(records) and manifest_matches(records)
    budget_ns = options.budget_ms * 1_000_000

    if controller_eligibility == "ineligible_provenance" or not provenance_valid:
        record["eligibility"] = "ineligible_provenance"
        elapsed_ns = _finish_approval_stage(stages, approval_started_ns)
        return 1, _complete_rejection(record, stages, elapsed_ns)
    elapsed_ns = perf_counter_ns() - SUPERVISOR_STARTED_NS
    if elapsed_ns >= budget_ns:
        record["eligibility"] = "ineligible_budget_exceeded"
        elapsed_ns = _finish_approval_stage(stages, approval_started_ns)
        return 1, _complete_rejection(record, stages, elapsed_ns)
    if not approved:
        code = record.get("child_return_code")
        invalid_code = code if isinstance(code, int) and code != 0 else completed.returncode
        record["eligibility"] = (
            controller_eligibility if isinstance(controller_eligibility, str)
            else "ineligible_runner_error")
        elapsed_ns = _finish_approval_stage(stages, approval_started_ns)
        return (invalid_code if invalid_code != 0 else 1,
                _complete_rejection(record, stages, elapsed_ns))
    if completed.returncode != 0:
        record["eligibility"] = "ineligible_runner_error"
        elapsed_ns = _finish_approval_stage(stages, approval_started_ns)
        return 2, _complete_rejection(record, stages, elapsed_ns)

    assert staged is not None
    stage_inspection = inspect_stage(snapshot, staged)
    elapsed_ns = _finish_approval_stage(stages, approval_started_ns)
    if isinstance(stage_inspection, PublicationCapabilityUnavailable):
        artifact["publication"] = {
            "status": "capability_unavailable",
            "reason": "anonymous_inode_unavailable",
            "detail": stage_inspection.detail,
        }
        record["eligibility"] = "ineligible_runner_error"
        record["detail"] = stage_inspection.detail
        return 2, _complete_rejection(record, stages, elapsed_ns)
    if not isinstance(stage_inspection, InspectedStage):
        record["eligibility"] = "ineligible_provenance"
        return 1, _complete_rejection(record, stages, elapsed_ns)

    if elapsed_ns >= budget_ns or stage_inspection.sha256 != expected_digest:
        with stage_inspection:
            record["eligibility"] = (
                "ineligible_budget_exceeded" if elapsed_ns >= budget_ns
                else "ineligible_provenance")
            return 1, _complete_rejection(record, stages, elapsed_ns)
    publish_started_ns = perf_counter_ns()
    try:
        publish_inspected_no_replace(stage_inspection, target)
    except CanonicalMayExistError as error:
        artifact.update({
            "status": "canonical_may_exist", "path": str(target),
            "staged_path": str(staged),
            "attempted_sha256": stage_inspection.sha256,
            "cleanup": cleanup_stage(staged),
            "publication": {"status": "canonical_may_exist",
                            "reason": "post_link_verification_error"},
        })
        record["artifact"] = artifact
        record["eligibility"] = "canonical_may_exist"
        record["detail"] = str(error)
        return 2, _complete_record(record, stages, elapsed_ns)
    except ComparatorProcessError as error:
        record["eligibility"] = "ineligible_runner_error"
        record["detail"] = str(error)
        return 2, _complete_rejection(record, stages, elapsed_ns)
    cleanup = cleanup_stage(staged)
    publish_finished_ns = perf_counter_ns()
    post_approval = [Stage(
        "artifact_publish", publish_started_ns, publish_finished_ns)]
    artifact.update({
        "status": "written",
        "path": str(target),
        "staged_path": str(staged),
        "file_sha256": stage_inspection.sha256,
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
