from __future__ import annotations

from typing import TypeAlias

from mapping_milp_model import JsonValue


ProviderRecord: TypeAlias = dict[str, JsonValue]
CANDIDATE_STATUSES = frozenset({
    "feasible", "infeasible", "invalid_input", "invalid_indices",
    "unsupported_numeric_range",
})
VALIDATION_STATUSES = frozenset({
    "feasible", "infeasible_mapping", "invalid_input", "invalid_indices",
    "unsupported_numeric_range",
})


def public_candidate(record: ProviderRecord) -> ProviderRecord:
    record_type = record.get("record_type")
    candidate_status = record.get("candidate_status")
    validation_status = record.get("validation_status")
    return_code = record.get("provider_return_code")
    numerator = record.get("objective_numerator")
    denominator = record.get("objective_denominator")
    return {
        "record_type": record_type
        if record_type == "candidate_validation" else "unrecognized",
        "candidate_status": candidate_status
        if isinstance(candidate_status, str)
        and candidate_status in CANDIDATE_STATUSES else "unrecognized",
        "validation_status": validation_status
        if isinstance(validation_status, str)
        and validation_status in VALIDATION_STATUSES else "unrecognized",
        "objective_numerator": numerator
        if type(numerator) is int and numerator >= 0 else None,
        "objective_denominator": denominator
        if type(denominator) is int and denominator > 0 else None,
        "provider_return_code": return_code
        if type(return_code) is int else None,
    }
