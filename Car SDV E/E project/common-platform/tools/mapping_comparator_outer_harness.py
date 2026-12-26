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
from mapping_comparator_public import (
    dependency_status,
    digest,
    outer_result_base,
    public_artifact,
    public_supervisor,
)
from mapping_comparator_receipt import (
    PairingMayExist,
    ReceiptCapabilityUnavailable,
    ReceiptError,
    publish_receipt,
    receipt_path,
    usable_observation,
)
from mapping_comparator_receipt_model import comparison_contract
from mapping_milp_model import JsonValue


def usage() -> str:
    return comparator_usage().replace(
        "mapping_comparator_supervisor.py",
        "mapping_comparator_outer_harness.py [--supervisor-runner PATH]",
    )


def _error(classification: str, reason: str) -> Record:
    return {
        "schema_version": 4,
        "record_type": "mapping_comparator_outer_result",
        "classification": classification,
        "reason": reason,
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


def _supervisor_record_valid(record: Record) -> bool:
    return (
        record.get("schema_version") == 3
        and record.get("record_type") == "mapping_comparator_result"
        and isinstance(record.get("eligibility"), str)
        and isinstance(record.get("artifact"), dict)
    )


def _observation(target: Path, supervisor_artifact: Record,
                  status: str) -> Record:
    expected = digest(supervisor_artifact.get("sha256"))
    observed = hash_file(target).sha256
    return {
        "status": status,
        "sha256_after_exit": observed,
        "supervisor_sha256": expected,
        "hash_matches_supervisor": expected is not None and observed == expected,
        "same_inode_guaranteed": False,
        "toctou_limit": (
            "post-exit path hashing cannot prove the same inode against "
            "same-user path replacement"
        ),
    }


def run(arguments: list[str]) -> tuple[int, Record]:
    runner, comparator_arguments = _harness_arguments(arguments)
    options = parse(
        comparator_arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    if path_entry_exists(target) or path_entry_exists(late_path(target)) or \
            path_entry_exists(receipt_path(target)):
        record = _error(
            "refused_preexisting_path",
            "preexisting_artifact_path")
        record["artifact"] = {"status": "preexisting_preserved"}
        return 2, record

    started_ns = perf_counter_ns()
    completed = subprocess.run(
        [sys.executable, str(runner), *comparator_arguments],
        check=False, capture_output=True, text=True)
    finished_ns = perf_counter_ns()
    elapsed_ns = finished_ns - started_ns
    supervisor = _decode(completed.stdout)
    if not _supervisor_record_valid(supervisor):
        raise ComparatorProcessError(
            detail="supervisor returned an invalid schema")
    result = outer_result_base(
        public_supervisor(supervisor, _artifact_record(supervisor)),
        completed.returncode, elapsed_ns,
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
            result["artifact"] = public_artifact(artifact)
        code = completed.returncode if completed.returncode != 0 else 1
        return code, result

    artifact_path = artifact.get("path")
    if artifact_path != str(target) or not target.is_file():
        result["classification"] = "posthoc_artifact_missing"
        result["artifact"] = public_artifact(artifact)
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

    proof_status = dependency_status(supervisor)
    default_runner = Path(__file__).with_name("mapping_comparator_supervisor.py")
    if runner.resolve() != default_runner.resolve():
        classification = "within_target_untrusted_supervisor_override"
        method_identity = "caller_override"
    elif supervisor.get("trusted_method_claim") is not True or \
            supervisor.get("method_identity") != "configured_builtin":
        classification = "within_target_untrusted_producer_override"
        method_identity = "caller_override"
    else:
        method_identity = "configured_builtin"
        classification = (
            "within_target_posthoc_observed"
            if proof_status == "complete"
            else f"within_target_provenance_{proof_status}"
        )
    try:
        receipt = publish_receipt(
            target, artifact, classification, proof_status, method_identity,
            elapsed_ns, options.budget_ms,
            method=options.method,
            comparison_contract=comparison_contract(
                options.method, options.fixture, options.objective,
                options.fixture_arguments, options.budget_ms))
    except PairingMayExist:
        result["classification"] = "pairing_may_exist"
        observation["status"] = "pairing_may_exist"
        result["receipt"] = {"status": "pairing_may_exist"}
        return 2, result
    except ReceiptCapabilityUnavailable:
        result["classification"] = "receipt_capability_unavailable"
        observation["status"] = "unpaired_artifact_preserved"
        result["receipt"] = {"status": "not_created"}
        return 2, result
    except ReceiptError:
        result["classification"] = "artifact_pairing_unavailable"
        observation["status"] = "unpaired_artifact_preserved"
        result["receipt"] = {"status": "not_created"}
        return 1, result
    result["classification"] = classification
    observation.update({
        "status": "paired_observation",
        "pairing_persisted": True,
    })
    result["receipt"] = {
        "status": "committed",
        "artifact_sha256": receipt.artifact_sha256,
        "classification": receipt.classification,
        "method": receipt.method,
        "comparison_contract": receipt.comparison_contract,
    }
    return (0 if usable_observation(receipt) else 1), result


def main() -> int:
    if sys.argv[1:] == ["--help"]:
        print(usage())
        return 0
    try:
        code, record = run(sys.argv[1:])
    except ComparatorInputError:
        print(json.dumps(_error("input_error", "invalid_arguments"),
                          separators=(",", ":")), flush=True)
        return 2
    except (ComparatorProcessError, OSError):
        print(json.dumps(_error(
            "harness_error", "local_or_protocol_failure"),
                          separators=(",", ":")), flush=True)
        return 2
    print(json.dumps(record, separators=(",", ":")), flush=True)
    return code


if __name__ == "__main__":
    raise SystemExit(main())
