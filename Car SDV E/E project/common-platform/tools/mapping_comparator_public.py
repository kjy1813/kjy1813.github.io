from __future__ import annotations

from string import hexdigits

from mapping_comparator_process import Record
from mapping_milp_model import JsonValue


def digest(value: JsonValue) -> str | None:
    if not isinstance(value, str) or len(value) != 64:
        return None
    return value.lower() if all(character in hexdigits for character in value) \
        else None


def public_artifact(record: Record) -> Record:
    statuses = {
        "not_created", "staged", "approved_staging", "written",
        "rejected_staging", "canonical_may_exist",
    }
    status = record.get("status")
    public: Record = {
        "status": status if status in statuses else "unrecognized",
    }
    for field in ("sha256", "file_sha256"):
        value = digest(record.get(field))
        if value is not None:
            public[field] = value
    return public


def dependency_status(record: Record) -> str:
    provenance = record.get("provenance")
    if not isinstance(provenance, dict):
        return "unavailable"
    status = provenance.get("dependency_proof_status")
    return status if status in ("complete", "partial", "unavailable") \
        else "unavailable"


def public_supervisor(record: Record, artifact: Record) -> Record:
    eligibility = record.get("eligibility")
    allowed_eligibility = {
        "approval_within_budget", "benchmark_proof_unavailable",
        "canonical_may_exist", "ineligible_budget_exceeded",
        "ineligible_input", "ineligible_method_limits_mismatch",
        "ineligible_method_objective_mismatch",
        "ineligible_method_policy_mismatch",
        "ineligible_method_record_mismatch", "ineligible_method_status",
        "ineligible_path_exists", "ineligible_provenance",
        "ineligible_runner_error",
    }
    method = record.get("method")
    allowed_methods = {
        "greedy", "local", "multi", "balanced", "adaptive",
        "incremental", "cycle", "four", "four_incremental", "scipy",
    }
    identity = record.get("method_identity")
    return {
        "schema_version": record.get("schema_version"),
        "record_type": record.get("record_type"),
        "eligibility": eligibility
        if eligibility in allowed_eligibility else "unrecognized",
        "detail_present": isinstance(record.get("detail"), str),
        "method": method if method in allowed_methods else None,
        "method_identity": identity if identity in {
            "configured_builtin", "caller_override"} else "unrecognized",
        "trusted_method_claim": record.get("trusted_method_claim") is True,
        "artifact": public_artifact(artifact),
        "dependency_proof_status": dependency_status(record),
    }


def outer_result_base(record: Record, return_code: int, elapsed_ns: int,
                      budget_ms: int, stderr: str) -> Record:
    return {
        "schema_version": 4,
        "record_type": "mapping_comparator_outer_result",
        "trusted_production_claim": False,
        "supervisor_return_code": return_code,
        "supervisor_stderr_present": bool(stderr),
        "supervisor": record,
        "external_e2e": {
            "clock": "perf_counter_ns",
            "scope":
                "outer_before_supervisor_spawn_through_stdout_capture_and_exit",
            "elapsed_ns": elapsed_ns,
            "target_ms": budget_ms,
            "complete_supervisor_subprocess": True,
            "interpretation": "deadline_compliance_only",
            "optimization_runtime_claimed": False,
            "child_budget_forwarding":
                "full_requested_budget_without_setup_subtraction",
            "candidate_evaluation_budget_comparability":
                "local_search_methods_only",
            "excluded_scope": {
                "operations": [
                    "post_exit_artifact_hash", "post_exit_classification",
                    "receipt_creation_and_publication",
                    "outer_result_serialization", "stdout_flush",
                    "outer_process_exit",
                ],
                "artifact_timing_binding": "classification_is_post_measurement",
            },
        },
    }
