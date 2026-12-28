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
    late_path,
    path_entry_exists,
)
from mapping_comparator_outer_evidence import (
    PrivateResultContext,
    paths_alias,
    post_exit_observation,
    publish_private_result,
    terminal_with_private,
)
from mapping_comparator_outer_supervisor import (
    decode_supervisor,
    supervisor_record_valid,
)
from mapping_comparator_public import (
    dependency_status,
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


def usage() -> str:
    return comparator_usage().replace(
        "mapping_comparator_supervisor.py",
        "mapping_comparator_outer_harness.py [--supervisor-runner PATH] "
        "[--private-execution-evidence PATH]")


def _error(classification: str, reason: str) -> Record:
    return {
        "schema_version": 4,
        "record_type": "mapping_comparator_outer_result",
        "classification": classification,
        "reason": reason,
        "trusted_production_claim": False,
        "artifact": {"status": "not_created"},
    }


def _take_harness_path(arguments: list[str], option: str) -> tuple[
        Path | None, list[str]]:
    remaining = list(arguments)
    if option not in remaining:
        return None, remaining
    index = remaining.index(option)
    if index + 1 >= len(remaining):
        raise ComparatorInputError(detail=f"missing value for {option}")
    value = Path(remaining[index + 1])
    del remaining[index:index + 2]
    if option in remaining:
        raise ComparatorInputError(detail=f"duplicate {option}")
    return value, remaining


def _harness_arguments(arguments: list[str]) -> tuple[
        Path, Path | None, list[str]]:
    runner, remaining = _take_harness_path(arguments, "--supervisor-runner")
    evidence, remaining = _take_harness_path(remaining, "--private-execution-evidence")
    default = Path(__file__).with_name("mapping_comparator_supervisor.py")
    return runner or default, evidence, remaining


def _artifact_record(record: Record) -> Record:
    artifact = record.get("artifact")
    return artifact if isinstance(artifact, dict) else {"status": "not_created"}


def run(arguments: list[str]) -> tuple[int, Record]:
    runner, evidence_path, comparator_arguments = _harness_arguments(arguments)
    options = parse(comparator_arguments, Path(__file__).with_name("mapping_milp.py"))
    target = options.artifact
    reserved_paths = (target, late_path(target), receipt_path(target))
    if evidence_path is not None:
        try:
            aliases_reserved = any(
                paths_alias(evidence_path, reserved) for reserved in reserved_paths)
        except ComparatorProcessError:
            result = _error("harness_error", "invalid_private_evidence_path")
            result["private_execution_evidence"] = {"status": "not_created"}
            return 2, result
        if aliases_reserved:
            return 2, _error(
                "refused_aliased_path", "private_evidence_path_alias")
    if path_entry_exists(target) or path_entry_exists(late_path(target)) or \
            path_entry_exists(receipt_path(target)) or \
            evidence_path is not None and path_entry_exists(evidence_path):
        record = _error(
            "refused_preexisting_path",
            "preexisting_artifact_path")
        record["artifact"] = {"status": "preexisting_preserved"}
        return 2, record

    started_ns = perf_counter_ns()
    try:
        completed = subprocess.run(
            [sys.executable, str(runner), *comparator_arguments],
            check=False, capture_output=True, text=True)
    except OSError:
        result = _error("harness_error", "supervisor_spawn_failed")
        return terminal_with_private(2, result, PrivateResultContext(
            evidence_path, options.method, {}, None, "spawn_failed"))
    finished_ns = perf_counter_ns()
    elapsed_ns = finished_ns - started_ns
    try:
        supervisor = decode_supervisor(completed.stdout)
    except ComparatorProcessError as error:
        failure_reason = "supervisor_invalid_json" \
            if error.detail == "supervisor returned invalid JSON" \
            else "supervisor_invalid_schema"
        result = _error("harness_error", "supervisor_protocol_failure")
        return terminal_with_private(2, result, PrivateResultContext(
            evidence_path, options.method, {}, completed, failure_reason))
    if not supervisor_record_valid(supervisor):
        result = _error("harness_error", "supervisor_protocol_failure")
        return terminal_with_private(2, result, PrivateResultContext(
            evidence_path, options.method, supervisor, completed,
            "supervisor_invalid_schema"))
    private_context = PrivateResultContext(
        evidence_path, options.method, supervisor, completed)
    result = outer_result_base(
        public_supervisor(supervisor, _artifact_record(supervisor)),
        completed.returncode, elapsed_ns,
        options.budget_ms, completed.stderr)
    supervisor_classification = supervisor.get("eligibility")
    artifact = _artifact_record(supervisor)
    if supervisor.get("method") != options.method:
        result["classification"] = "supervisor_method_mismatch"
        result["artifact"] = public_artifact(artifact)
        return terminal_with_private(1, result, private_context)

    if completed.returncode != 0 \
            or supervisor_classification != "approval_within_budget":
        classification = (
            "benchmark_proof_unavailable"
            if supervisor_classification == "benchmark_proof_unavailable"
            else "supervisor_rejected"
        )
        result["classification"] = classification
        if path_entry_exists(target) and target.is_file():
            result["artifact"] = post_exit_observation(
                target, artifact, "unexpected_artifact_preserved")
        else:
            result["artifact"] = public_artifact(artifact)
        code = completed.returncode if completed.returncode != 0 else 1
        return terminal_with_private(code, result, private_context)

    artifact_path = artifact.get("path")
    if artifact_path != str(target) or not target.is_file():
        result["classification"] = "posthoc_artifact_missing"
        result["artifact"] = public_artifact(artifact)
        return terminal_with_private(1, result, private_context)
    observation = post_exit_observation(
        target, artifact, "observed_after_exit")
    result["artifact"] = observation
    if observation.get("hash_matches_supervisor") is not True:
        result["classification"] = "posthoc_artifact_mismatch"
        observation["status"] = "posthoc_ineligible_preserved"
        return terminal_with_private(1, result, private_context)
    if elapsed_ns >= options.budget_ms * 1_000_000:
        result["classification"] = "posthoc_ineligible"
        observation["status"] = "posthoc_ineligible_preserved"
        return terminal_with_private(1, result, private_context)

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
    result["classification"] = classification
    evidence_code, evidence_digest = publish_private_result(result, private_context)
    if evidence_code is not None:
        return evidence_code, result
    try:
        receipt = publish_receipt(
            target, artifact, classification, proof_status, method_identity,
            elapsed_ns, options.budget_ms,
            method=options.method,
            comparison_contract=comparison_contract(
                options.method, options.fixture, options.objective,
                options.fixture_arguments, options.budget_ms),
            private_execution_evidence_sha256=evidence_digest)
    except PairingMayExist:
        result["execution_classification"] = classification
        result["classification"] = "pairing_may_exist"
        observation["status"] = "pairing_may_exist"
        result["receipt"] = {"status": "pairing_may_exist"}
        return 2, result
    except ReceiptCapabilityUnavailable:
        result["execution_classification"] = classification
        result["classification"] = "receipt_capability_unavailable"
        observation["status"] = "unpaired_artifact_preserved"
        result["receipt"] = {"status": "not_created"}
        return 2, result
    except ReceiptError:
        result["execution_classification"] = classification
        result["classification"] = "artifact_pairing_unavailable"
        observation["status"] = "unpaired_artifact_preserved"
        result["receipt"] = {"status": "not_created"}
        return 1, result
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
        "private_execution_evidence_sha256":
            receipt.private_execution_evidence_sha256,
    }
    return (0 if usable_observation(
        receipt,
        private_execution_evidence_verified=evidence_digest is not None,
    ) else 1), result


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
    except (ComparatorProcessError, OSError, ReceiptError, RuntimeError):
        print(json.dumps(_error(
            "harness_error", "local_or_protocol_failure"),
                          separators=(",", ":")), flush=True)
        return 2
    print(json.dumps(record, separators=(",", ":")), flush=True)
    return code


if __name__ == "__main__":
    raise SystemExit(main())
