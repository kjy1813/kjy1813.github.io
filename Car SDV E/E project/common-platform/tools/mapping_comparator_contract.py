from __future__ import annotations

from dataclasses import dataclass
from hashlib import sha256
import json

from mapping_comparator_process import Record
from mapping_comparator_public import digest
from mapping_milp_model import JsonValue


METHODS = {
    "greedy", "local", "multi", "balanced", "adaptive", "incremental",
    "cycle", "four", "four_incremental", "scipy",
}
LEGACY_METHODS = frozenset({
    "greedy", "local", "multi", "balanced", "adaptive", "incremental",
    "cycle", "scipy",
})
FOUR_METHODS = LEGACY_METHODS | {"four"}
LEGACY_COMPARABILITY = {
    "comparable_methods": [
        "local", "multi", "balanced", "adaptive", "incremental", "cycle"],
    "excluded_methods": ["greedy", "scipy"],
}
FOUR_COMPARABILITY = {
    "comparable_methods": [
        "local", "multi", "balanced", "adaptive", "incremental", "cycle",
        "four"],
    "excluded_methods": ["greedy", "scipy"],
}
COMPARABILITY = {
    "comparable_methods": [*FOUR_COMPARABILITY["comparable_methods"],
                           "four_incremental"],
    "excluded_methods": ["greedy", "scipy"],
}


@dataclass(frozen=True, slots=True)
class ComparisonContractError(Exception):
    reason: str

    def __str__(self) -> str:
        return self.reason


def _canonical_sha256(value: Record) -> str:
    canonical = json.dumps(
        value, sort_keys=True, separators=(",", ":")).encode("utf-8")
    return sha256(canonical).hexdigest()


def _method_attribution_sha256(method: str, comparison_sha256: str) -> str:
    return _canonical_sha256({
        "comparison_sha256": comparison_sha256,
        "method": method,
    })


def build_comparison_contract(
        method: str, fixture: str, objective: str,
        fixture_arguments: tuple[str, ...], target_ms: int) -> Record:
    if method not in METHODS or fixture not in {"sized", "diversified"} or \
            objective not in {"nominal", "robust"} or target_ms <= 0 or \
            not all(argument for argument in fixture_arguments):
        raise ComparisonContractError("invalid_comparison_contract_input")
    deadline: Record = {
        "target_ms": target_ms,
        "interpretation": "deadline_compliance_only",
        "child_budget_forwarding":
            "full_requested_budget_without_setup_subtraction",
        "optimization_runtime_claimed": False,
    }
    held_constant_contract: Record = {
        "fixture": fixture,
        "objective": objective,
        "fixture_arguments": list(fixture_arguments),
        "deadline": deadline,
        "candidate_evaluation_budget_comparability": COMPARABILITY,
    }
    comparison_digest = _canonical_sha256(held_constant_contract)
    return {
        "comparison_sha256": comparison_digest,
        "method_attribution_sha256": _method_attribution_sha256(
            method, comparison_digest),
        "fixture": fixture,
        "objective": objective,
        "deadline": deadline,
        "candidate_evaluation_budget_comparability": COMPARABILITY,
    }


def validated_comparison_contract(
        value: JsonValue, target_ms: int, method: str) -> Record:
    if not isinstance(value, dict):
        raise ComparisonContractError("invalid_comparison_contract")
    legacy = set(value) == {
        "sha256", "fixture", "objective", "deadline",
        "candidate_evaluation_budget_comparability",
    }
    current = set(value) == {
        "comparison_sha256", "method_attribution_sha256", "fixture",
        "objective", "deadline", "candidate_evaluation_budget_comparability",
    }
    if not legacy and not current:
        raise ComparisonContractError("invalid_comparison_contract")
    comparison_digest = digest(value.get(
        "sha256" if legacy else "comparison_sha256"))
    fixture = value.get("fixture")
    objective = value.get("objective")
    deadline = value.get("deadline")
    if comparison_digest is None or fixture not in {"sized", "diversified"} or \
            objective not in {"nominal", "robust"} or deadline != {
                "target_ms": target_ms,
                "interpretation": "deadline_compliance_only",
                "child_budget_forwarding":
                    "full_requested_budget_without_setup_subtraction",
                "optimization_runtime_claimed": False,
            } or value.get("candidate_evaluation_budget_comparability") not in \
            (LEGACY_COMPARABILITY, FOUR_COMPARABILITY, COMPARABILITY):
        raise ComparisonContractError("invalid_comparison_contract")
    observed_comparability = value.get(
        "candidate_evaluation_budget_comparability")
    assert isinstance(observed_comparability, dict)
    if observed_comparability == LEGACY_COMPARABILITY and \
            method not in LEGACY_METHODS:
        raise ComparisonContractError("legacy_comparison_method_mismatch")
    if observed_comparability == FOUR_COMPARABILITY and \
            method not in FOUR_METHODS:
        raise ComparisonContractError("legacy_comparison_method_mismatch")
    common: Record = {
        "fixture": fixture,
        "objective": objective,
        "deadline": deadline,
        "candidate_evaluation_budget_comparability": observed_comparability,
    }
    if legacy:
        return {"sha256": comparison_digest, **common}
    attribution_digest = digest(value.get("method_attribution_sha256"))
    if attribution_digest != _method_attribution_sha256(
            method, comparison_digest):
        raise ComparisonContractError("invalid_method_attribution_digest")
    return {
        "comparison_sha256": comparison_digest,
        "method_attribution_sha256": attribution_digest,
        **common,
    }


def validate_legacy_comparison_contract(
        value: JsonValue, target_ms: int) -> None:
    if not isinstance(value, dict) or set(value) != {
            "fixture", "objective", "fixture_arguments", "deadline",
            "candidate_evaluation_budget_comparability"}:
        raise ComparisonContractError("invalid_legacy_comparison_contract")
    arguments = value.get("fixture_arguments")
    if not isinstance(arguments, list) or not all(
            isinstance(argument, str) and argument for argument in arguments) or \
            value.get("deadline") != {
                "target_ms": target_ms,
                "interpretation": "deadline_compliance_only",
                "child_budget_forwarding":
                    "full_requested_budget_without_setup_subtraction",
                "optimization_runtime_claimed": False,
            } or value.get("candidate_evaluation_budget_comparability") != \
            LEGACY_COMPARABILITY:
        raise ComparisonContractError("invalid_legacy_comparison_contract")
